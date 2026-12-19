/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include "convert.h"
#include "ST7735.h"
#include "StringConversion.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define RX_BUF_SIZE        64U      /* ring buffer between RX ISR and main loop */
#define FRAME_HEADER       0xA5U
#define FRAME_LEN          6U       /* [HDR][b0][b1][b2][b3][XOR] */

/* 1 = transmit fixed pattern 0x12345678 instead of potentiometer angle */
#define USE_TEST_PATTERN   0
#define TEST_PATTERN       0x12345678UL

/* 1 = show raw received bytes (last byte in binary, byte count, last 4 hex) */
#define DEBUG_RAW          0

/* IR link baud rate (both boards must match).
 * 600U gives 1666 us/bit to absorb Flying Fish phototransistor fall-time lag.
 * Drop to 300U if uartErrCount still climbs occasionally. */
#define LINK_BAUD   1500U   /* must be >= ~1300 on 84 MHz APB2; 2400 also works */
#define FULL_BIT_US        (1000000UL / LINK_BAUD)
#define HALF_BIT_US        (FULL_BIT_US / 2UL)

/* Match the white PB7 level shown beside "RAW:" when no IR is hitting the sensor:
 *   0U = Flying Fish DO idles LOW (0) with no IR, pulses HIGH (1) on IR
 *   1U = Flying Fish DO idles HIGH (1) with no IR, pulls LOW (0) on IR */
#define RX_IDLE_LEVEL      1U
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
volatile uint16_t ADC_Data = 0;
volatile uint32_t Position = 0;

volatile uint16_t ADCMail = 0;
volatile uint8_t ADCStatus = 0;

static char PositionText[16];
static uint32_t lastPeriodTick = 0;

/* Ring buffer for decoded RX bytes */
static volatile uint8_t  rxBuf[RX_BUF_SIZE];
static volatile uint8_t  rxHead = 0;
static volatile uint8_t  rxTail = 0;

/* Software UART RX state machine (PB7 EXTI + TIM4) */
static volatile uint8_t  swRxState  = 0;   /* 0=idle, 1=start, 2=data, 3=stop */
static volatile uint8_t  swRxBitIdx = 0;
static volatile uint8_t  swRxShift  = 0;

/* Diagnostics */
static volatile uint32_t uartErrCount = 0;   /* framing / glitch errors */
static volatile uint32_t rxDropped    = 0;   /* ring buffer full        */
static uint32_t framesOk  = 0;
static uint32_t framesBad = 0;

/* TX frame buffer (must persist during non-blocking HAL_UART_Transmit_IT) */
static uint8_t txFrame[FRAME_LEN];
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static void UART_IR_Init(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static volatile uint32_t rawCount = 0;
static uint8_t rawLast[4] = {0};

static void U32ToDec(uint32_t v, char *out)
{
    char tmp[11];
    uint8_t n = 0;
    do {
        tmp[n++] = (char)('0' + (v % 10U));
        v /= 10U;
    } while (v && n < 10U);

    uint8_t i = 0;
    while (n) out[i++] = tmp[--n];
    while (i < 10U) out[i++] = ' ';
    out[10] = '\0';
}

static void FmtN(uint32_t v, char *out, uint8_t digits)
{
    for (uint8_t i = digits; i > 0; i--)
    {
        out[i - 1U] = (char)('0' + (v % 10U));
        v /= 10U;
    }
}

static void BytesToHex(const uint8_t *b, char *out)
{
    static const char hx[] = "0123456789ABCDEF";
    uint8_t o = 0;
    for (uint8_t i = 0; i < 4U; i++)
    {
        out[o++] = hx[b[i] >> 4];
        out[o++] = hx[b[i] & 0x0F];
        if (i < 3U) out[o++] = ' ';
    }
    out[o] = '\0';
}

/* PB6: standard hardware USART1_TX (idles HIGH -> cathode-wired IR LED OFF).
 * PB7: edge-triggered EXTI input + 1 MHz TIM4 bit-center sampler. */
static void UART_IR_Init(void)
{
    GPIO_InitTypeDef g = {0};

    /* PB6: standard USART1_TX */
    g.Pin       = GPIO_PIN_6;
    g.Mode      = GPIO_MODE_AF_PP;
    g.Pull      = GPIO_NOPULL;
    g.Speed     = GPIO_SPEED_FREQ_LOW;
    g.Alternate = GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOB, &g);

    /* PB7: trigger on active transition away from RX_IDLE_LEVEL */
    g.Pin       = GPIO_PIN_7;
#if (RX_IDLE_LEVEL == 1U)
    g.Mode      = GPIO_MODE_IT_FALLING;
    g.Pull      = GPIO_PULLUP;
#else
    g.Mode      = GPIO_MODE_IT_RISING;
    g.Pull      = GPIO_PULLDOWN;
#endif
    g.Speed     = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &g);

    /* Configure TIM4 at 1 MHz (1 tick = 1 us) */
    __HAL_RCC_TIM4_CLK_ENABLE();
    uint32_t timClk = HAL_RCC_GetPCLK1Freq() * 2U; /* 84 MHz on STM32F401 */
    TIM4->CR1  = 0;
    TIM4->PSC  = (uint16_t)((timClk / 1000000UL) - 1U);
    TIM4->ARR  = (uint16_t)(HALF_BIT_US - 1U);
    TIM4->EGR  = TIM_EGR_UG;
    TIM4->SR   = 0;
    TIM4->DIER = TIM_DIER_UIE;

    /* Give RX edge/timer highest priority so TIM3 ADC polling cannot delay sampling */
    HAL_NVIC_SetPriority(TIM3_IRQn, 2, 0);

    HAL_NVIC_SetPriority(EXTI9_5_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);

    HAL_NVIC_SetPriority(TIM4_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(TIM4_IRQn);
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ADC1_Init();
  MX_SPI1_Init();
  MX_TIM3_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  huart1.Init.BaudRate = LINK_BAUD;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
      Error_Handler();
  }

  UART_IR_Init();

  ST7735_Init();
  ST7735_FillScreen(ST7735_BLACK);

  ST7735_DrawString(10, 8, "ROTATION:", ST7735_WHITE, ST7735_BLACK);
  ST7735_DrawString(88, 28, "RAD", ST7735_WHITE, ST7735_BLACK);

  ST7735_DrawString(6, 54, "RAW:", ST7735_WHITE, ST7735_BLACK);
  ST7735_DrawString(6, 96, "RX ROT:", ST7735_WHITE, ST7735_BLACK);
  ST7735_DrawString(88, 116, "RAD", ST7735_WHITE, ST7735_BLACK);

  HAL_NVIC_SetPriority(SysTick_IRQn, 0, 0);

  __HAL_TIM_SET_COUNTER(&htim3, 0);
  __HAL_TIM_CLEAR_FLAG(&htim3, TIM_FLAG_UPDATE);
  if (HAL_TIM_Base_Start_IT(&htim3) != HAL_OK)
  {
      Error_Handler();
  }
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    static uint8_t  win[FRAME_LEN];
    static uint8_t  winCnt = 0;
    static uint8_t  latestFrame[4] = {0};
    static uint32_t latestVal = 0;

    /* 1. Update local potentiometer rotation from TIM3 ADC interrupt */
    if (ADCStatus == 1)
    {
        uint32_t primask = __get_PRIMASK();
        __disable_irq();
        ADC_Data = ADCMail;
        ADCStatus = 0;
        __set_PRIMASK(primask);

        Position = Convert(ADC_Data);
        Fix2String(Position, PositionText);
        ST7735_DrawString(10, 28, PositionText, ST7735_GREEN, ST7735_BLACK);
    }

    /* 2. Drain RX ring buffer with sliding-window frame parser */
    while (rxTail != rxHead)
    {
        uint8_t b = rxBuf[rxTail];
        rxTail = (uint8_t)((rxTail + 1U) % RX_BUF_SIZE);

        rawCount++;
        rawLast[0] = rawLast[1];
        rawLast[1] = rawLast[2];
        rawLast[2] = rawLast[3];
        rawLast[3] = b;

        if (winCnt < FRAME_LEN)
        {
            win[winCnt++] = b;
        }
        else
        {
            memmove(win, win + 1, FRAME_LEN - 1U);
            win[FRAME_LEN - 1U] = b;
        }

        if (winCnt == FRAME_LEN && win[0] == FRAME_HEADER)
        {
            uint8_t x = (uint8_t)(win[1] ^ win[2] ^ win[3] ^ win[4]);
            if (x == win[5])
            {
                uint32_t candidate = (uint32_t)win[1]
                                   | ((uint32_t)win[2] << 8)
                                   | ((uint32_t)win[3] << 16)
                                   | ((uint32_t)win[4] << 24);

#if USE_TEST_PATTERN
                if (1)
#else
                if (candidate <= 4712U)
#endif
                {
                    memcpy(latestFrame, &win[1], 4);
                    latestVal = candidate;
                    framesOk++;
                    winCnt = 0;
                }
                else
                {
                    framesBad++;
                }
            }
            else
            {
                framesBad++;
            }
        }
    }

    /* 3. Every 100 ms: transmit one frame on PB6 and refresh RX HUD */
    if (HAL_GetTick() - lastPeriodTick >= 100)
    {
        lastPeriodTick = HAL_GetTick();

        if (huart1.gState == HAL_UART_STATE_READY)
        {
#if USE_TEST_PATTERN
            uint32_t txData = (uint32_t)TEST_PATTERN;
#else
            uint32_t txData = Position;
#endif
            txFrame[0] = FRAME_HEADER;
            memcpy(&txFrame[1], &txData, 4);
            txFrame[5] = (uint8_t)(txFrame[1] ^ txFrame[2] ^ txFrame[3] ^ txFrame[4]);
            HAL_UART_Transmit_IT(&huart1, txFrame, FRAME_LEN);
        }

#if DEBUG_RAW
        {
            char bitText[9], decText[11], hexText[12];
            for (uint8_t i = 0; i < 8; i++)
            {
                bitText[i] = (rawLast[3] & (1U << (7 - i))) ? '1' : '0';
            }
            bitText[8] = '\0';
            U32ToDec(rawCount, decText);
            BytesToHex(rawLast, hexText);
            ST7735_DrawString(6, 74,  bitText, ST7735_YELLOW, ST7735_BLACK);
            ST7735_DrawString(6, 116, decText, ST7735_CYAN,   ST7735_BLACK);
            ST7735_DrawString(6, 136, hexText, ST7735_CYAN,   ST7735_BLACK);
        }
#else
        {
            char rawText[12], decText[11], cntText[12], cnt[4];
            uint8_t last3[4] = { rawLast[1], rawLast[2], rawLast[3], 0 };

            BytesToHex(last3, rawText);
            rawText[8] = '\0';
            Fix2String(latestVal, decText);

            cntText[0] = 'R'; FmtN(rawCount, &cntText[1], 4);
            cntText[5] = ' ';
            cntText[6] = 'K'; FmtN(framesOk, &cntText[7], 3);
            cntText[10] = '\0';

            /* Live level of PB7 */
            char pin[2] = {
                (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_7) == GPIO_PIN_SET) ? '1' : '0',
                '\0'
            };
            ST7735_DrawString(66, 54, pin, ST7735_WHITE, ST7735_BLACK);

            ST7735_DrawString(6, 74,  rawText, ST7735_YELLOW, ST7735_BLACK);
            ST7735_DrawString(6, 116, decText, ST7735_CYAN,   ST7735_BLACK);
            ST7735_DrawString(6, 136, cntText, ST7735_CYAN,   ST7735_BLACK);

            FmtN(uartErrCount, cnt, 3); cnt[3] = '\0';
            ST7735_DrawString(90, 96, cnt, ST7735_GREEN, ST7735_BLACK);
            FmtN(framesBad, cnt, 2);    cnt[2] = '\0';
            ST7735_DrawString(100, 54, cnt, ST7735_RED, ST7735_BLACK);
        }
#endif
    }
    /* USER CODE END 3 */
  }
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 25;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM3)
    {
        ADCMail = ADC_Average();
        ADCStatus = 1;
    }
}

/* Active edge on PB7 marks the beginning of the UART Start bit */
void EXTI9_5_IRQHandler(void)
{
    if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_7) != RESET)
    {
        __HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_7);

        if (swRxState == 0U)
        {
            EXTI->IMR &= ~EXTI_IMR_MR7;     /* mask EXTI7 while sampling byte */
            swRxState  = 1U;
            swRxBitIdx = 0U;
            swRxShift  = 0U;

            TIM4->CR1 &= ~TIM_CR1_CEN;
            TIM4->CNT  = 0U;
            TIM4->ARR  = (uint16_t)(HALF_BIT_US - 1U);
            TIM4->EGR  = TIM_EGR_UG;
            TIM4->SR   = 0U;
            TIM4->CR1 |= TIM_CR1_CEN;
        }
    }
}

/* TIM4 samples PB7 at bit centers relative to RX_IDLE_LEVEL */
void TIM4_IRQHandler(void)
{
    if ((TIM4->SR & TIM_SR_UIF) != 0U)
    {
        TIM4->SR = (uint16_t)~TIM_SR_UIF;
        uint8_t pinLevel = ((GPIOB->IDR & GPIO_PIN_7) != 0U) ? 1U : 0U;
        uint8_t isIdle   = (pinLevel == RX_IDLE_LEVEL) ? 1U : 0U;

        if (swRxState == 1U)
        {
            /* Verify middle of Start bit is still active (!isIdle) */
            if (!isIdle)
            {
                TIM4->ARR = (uint16_t)(FULL_BIT_US - 1U);
                swRxState = 2U;
            }
            else
            {
                /* Short noise spike: abort and re-arm EXTI7 */
                TIM4->CR1 &= ~TIM_CR1_CEN;
                swRxState  = 0U;
                EXTI->PR   = GPIO_PIN_7;
                EXTI->IMR |= EXTI_IMR_MR7;
            }
        }
        else if (swRxState == 2U)
        {
            /* Data bit (LSB first): idle level = 1, active level = 0 */
            if (isIdle)
            {
                swRxShift |= (uint8_t)(1U << swRxBitIdx); //remove all bit in shift reg
            }
            swRxBitIdx++;
            if (swRxBitIdx >= 8U)
            {
                swRxState = 3U;
            }
        }
        else if (swRxState == 3U)
        {
            /* Verify middle of Stop bit has returned to idle level */
            if (isIdle)
            {
                uint8_t nextHead = (uint8_t)((rxHead + 1U) % RX_BUF_SIZE);
                if (nextHead != rxTail)
                {
                    rxBuf[rxHead] = swRxShift;
                    rxHead = nextHead;
                }
                else
                {
                    rxDropped++;
                }
            }
            else
            {
                uartErrCount++;
            }

            TIM4->CR1 &= ~TIM_CR1_CEN;
            swRxState  = 0U;
            EXTI->PR   = GPIO_PIN_7;
            EXTI->IMR |= EXTI_IMR_MR7;
        }
    }
}
/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
