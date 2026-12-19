/*
 * ST7735.c
 *
 *  Created on: Nov 28, 2026
 *      Author: ADMIN
 */

#include "ST7735.h"
#include "main.h"
#include "spi.h"

void ST7735_Select(void)
{
    HAL_GPIO_WritePin(LCD_CS_GPIO_Port,
                      LCD_CS_Pin,
                      GPIO_PIN_RESET);
}

void ST7735_Unselect(void)
{
    HAL_GPIO_WritePin(LCD_CS_GPIO_Port,
                      LCD_CS_Pin,
                      GPIO_PIN_SET);
}

void SPIOutCommand(uint8_t command)
{
    HAL_GPIO_WritePin(LCD_DC_GPIO_Port,
                      LCD_DC_Pin,
                      GPIO_PIN_RESET);

    if (HAL_SPI_Transmit(&hspi1, &command, 1, 100) != HAL_OK)
    {
        ST7735_Unselect();
        Error_Handler();
    }
}

void SPIOutData(uint8_t data)
{
    HAL_GPIO_WritePin(LCD_DC_GPIO_Port,
                      LCD_DC_Pin,
                      GPIO_PIN_SET);

    if (HAL_SPI_Transmit(&hspi1, &data, 1, 100) != HAL_OK)
    {
        ST7735_Unselect();
        Error_Handler();
    }
}
static void ST7735_WriteDataBuffer(const uint8_t *data,
                                  uint16_t size)
{
    HAL_GPIO_WritePin(LCD_DC_GPIO_Port,
                      LCD_DC_Pin,
                      GPIO_PIN_SET);

    if (HAL_SPI_Transmit(&hspi1,
                         (uint8_t *)data,
                         size,
                         100) != HAL_OK)
    {
        ST7735_Unselect();
        Error_Handler();
    }
}

static void ST7735_WriteRegister(uint8_t command,
                                 const uint8_t *data,
                                 uint8_t length)
{
    ST7735_Select();

    SPIOutCommand(command);

    for (uint8_t i = 0; i < length; i++)
    {
        SPIOutData(data[i]);
    }

    ST7735_Unselect();
}


void ST7735_Init(void)
{
    ST7735_Unselect();

    // Hardware Reset
    HAL_GPIO_WritePin(LCD_RST_GPIO_Port,
                      LCD_RST_Pin, GPIO_PIN_SET);
    HAL_Delay(10);

    HAL_GPIO_WritePin(LCD_RST_GPIO_Port,
                      LCD_RST_Pin, GPIO_PIN_RESET);
    HAL_Delay(20);

    HAL_GPIO_WritePin(LCD_RST_GPIO_Port,
                      LCD_RST_Pin, GPIO_PIN_SET);
    HAL_Delay(150);

    // Software Reset
    ST7735_WriteRegister(0x01, 0, 0);
    HAL_Delay(150);

    // Sleep Out
    ST7735_WriteRegister(0x11, 0, 0);
    HAL_Delay(500);

    // Frame Rate Control
    ST7735_WriteRegister(0xB1,
        (uint8_t[]){0x01, 0x2C, 0x2D}, 3);

    ST7735_WriteRegister(0xB2,
        (uint8_t[]){0x01, 0x2C, 0x2D}, 3);

    ST7735_WriteRegister(0xB3,
        (uint8_t[]){0x01, 0x2C, 0x2D,
                    0x01, 0x2C, 0x2D}, 6);

    // Display Inversion Control
    ST7735_WriteRegister(0xB4,
        (uint8_t[]){0x07}, 1);

    // Power Control
    ST7735_WriteRegister(0xC0,
        (uint8_t[]){0xA2, 0x02, 0x84}, 3);

    ST7735_WriteRegister(0xC1,
        (uint8_t[]){0xC5}, 1);

    ST7735_WriteRegister(0xC2,
        (uint8_t[]){0x0A, 0x00}, 2);

    ST7735_WriteRegister(0xC3,
        (uint8_t[]){0x8A, 0x2A}, 2);

    ST7735_WriteRegister(0xC4,
        (uint8_t[]){0x8A, 0xEE}, 2);

    // VCOM Control
    ST7735_WriteRegister(0xC5,
        (uint8_t[]){0x0E}, 1);

    // Inversion Off
    ST7735_WriteRegister(0x20, 0, 0);

    // Memory Data Access Control
    ST7735_WriteRegister(0x36,
        (uint8_t[]){0x00}, 1);

    // RGB565 - 16 bits per pixel
    ST7735_WriteRegister(0x3A,
        (uint8_t[]){0x05}, 1);

    // Positive Gamma
    ST7735_WriteRegister(0xE0,
        (uint8_t[]){
            0x02, 0x1C, 0x07, 0x12,
            0x37, 0x32, 0x29, 0x2D,
            0x29, 0x25, 0x2B, 0x39,
            0x00, 0x01, 0x03, 0x10
        }, 16);

    // Negative Gamma
    ST7735_WriteRegister(0xE1,
        (uint8_t[]){
            0x03, 0x1D, 0x07, 0x06,
            0x2E, 0x2C, 0x29, 0x2D,
            0x2E, 0x2E, 0x37, 0x3F,
            0x00, 0x00, 0x02, 0x10
        }, 16);

    // Normal Display Mode
    ST7735_WriteRegister(0x13, 0, 0);
    HAL_Delay(10);

    // Display ON
    ST7735_WriteRegister(0x29, 0, 0);
    HAL_Delay(100);
}

static void ST7735_SetAddressWindow(uint16_t x0,
                                    uint16_t y0,
                                    uint16_t x1,
                                    uint16_t y1)
{
    uint8_t columnData[4] = {
        x0 >> 8,
        x0 & 0xFF,
        x1 >> 8,
        x1 & 0xFF
    };

    uint8_t rowData[4] = {
        y0 >> 8,
        y0 & 0xFF,
        y1 >> 8,
        y1 & 0xFF
    };

    // Column Address Set
    SPIOutCommand(0x2A);
    ST7735_WriteDataBuffer(columnData, 4);

    // Row Address Set
    SPIOutCommand(0x2B);
    ST7735_WriteDataBuffer(rowData, 4);

    // Memory Write
    SPIOutCommand(0x2C);
}
void ST7735_DrawPixel(uint16_t x,
                      uint16_t y,
                      uint16_t color)
{
    if (x >= ST7735_WIDTH ||
        y >= ST7735_HEIGHT)
    {
        return;
    }

    uint8_t pixelData[2] = {
        color >> 8,
        color & 0xFF
    };

    ST7735_Select();

    ST7735_SetAddressWindow(x, y, x, y);

    ST7735_WriteDataBuffer(pixelData, 2);

    ST7735_Unselect();
}
void ST7735_FillRect(uint16_t x,
                     uint16_t y,
                     uint16_t w,
                     uint16_t h,
                     uint16_t color)
{
    // Check boundaries
    if (x >= ST7735_WIDTH ||
        y >= ST7735_HEIGHT ||
        w == 0 || h == 0)
    {
        return;
    }

    // Clip rectangle
    if (w > ST7735_WIDTH - x)
    {
        w = ST7735_WIDTH - x;
    }

    if (h > ST7735_HEIGHT - y)
    {
        h = ST7735_HEIGHT - y;
    }

    // Buffer for 256 RGB565 pixels
    static uint8_t buffer[512];

    uint32_t remaining = (uint32_t)w * h;

    uint16_t prepared =
        (remaining > 256U) ? 256U : remaining;

    uint8_t highByte = color >> 8;
    uint8_t lowByte  = color & 0xFF;

    // Prepare color buffer
    for (uint16_t i = 0; i < prepared; i++)
    {
        buffer[2 * i]     = highByte;
        buffer[2 * i + 1] = lowByte;
    }

    ST7735_Select();

    ST7735_SetAddressWindow(x, y,
                            x + w - 1,
                            y + h - 1);

    // Transmit data in blocks
    while (remaining > 0)
    {
        uint16_t chunk =
            (remaining > prepared) ?
            prepared : remaining;

        ST7735_WriteDataBuffer(buffer, chunk * 2);

        remaining -= chunk;
    }

    ST7735_Unselect();
}
void ST7735_FillScreen(uint16_t color)
{
    ST7735_FillRect(0, 0,
                    ST7735_WIDTH,
                    ST7735_HEIGHT,
                    color);
}

static const uint8_t Font5x7[59][5] =
{
    [' ' - ' '] = {0x00,0x00,0x00,0x00,0x00},
    ['!' - ' '] = {0x00,0x00,0x5F,0x00,0x00},
    ['*' - ' '] = {0x14,0x08,0x3E,0x08,0x14},
    ['-' - ' '] = {0x08,0x08,0x08,0x08,0x08},
    ['.' - ' '] = {0x00,0x60,0x60,0x00,0x00},
    [':' - ' '] = {0x00,0x36,0x36,0x00,0x00},
    ['?' - ' '] = {0x02,0x01,0x51,0x09,0x06},

    // Numbers
    ['0' - ' '] = {0x3E,0x51,0x49,0x45,0x3E},
    ['1' - ' '] = {0x00,0x42,0x7F,0x40,0x00},
    ['2' - ' '] = {0x42,0x61,0x51,0x49,0x46},
    ['3' - ' '] = {0x21,0x41,0x45,0x4B,0x31},
    ['4' - ' '] = {0x18,0x14,0x12,0x7F,0x10},
    ['5' - ' '] = {0x27,0x45,0x45,0x45,0x39},
    ['6' - ' '] = {0x3C,0x4A,0x49,0x49,0x30},
    ['7' - ' '] = {0x01,0x71,0x09,0x05,0x03},
    ['8' - ' '] = {0x36,0x49,0x49,0x49,0x36},
    ['9' - ' '] = {0x06,0x49,0x49,0x29,0x1E},

    // Uppercase letters
    ['A' - ' '] = {0x7E,0x11,0x11,0x11,0x7E},
    ['B' - ' '] = {0x7F,0x49,0x49,0x49,0x36},
    ['C' - ' '] = {0x3E,0x41,0x41,0x41,0x22},
    ['D' - ' '] = {0x7F,0x41,0x41,0x22,0x1C},
    ['E' - ' '] = {0x7F,0x49,0x49,0x49,0x41},
    ['F' - ' '] = {0x7F,0x09,0x09,0x09,0x01},
    ['G' - ' '] = {0x3E,0x41,0x49,0x49,0x7A},
    ['H' - ' '] = {0x7F,0x08,0x08,0x08,0x7F},
    ['I' - ' '] = {0x00,0x41,0x7F,0x41,0x00},
    ['J' - ' '] = {0x20,0x40,0x41,0x3F,0x01},
    ['K' - ' '] = {0x7F,0x08,0x14,0x22,0x41},
    ['L' - ' '] = {0x7F,0x40,0x40,0x40,0x40},
    ['M' - ' '] = {0x7F,0x02,0x0C,0x02,0x7F},
    ['N' - ' '] = {0x7F,0x04,0x08,0x10,0x7F},
    ['O' - ' '] = {0x3E,0x41,0x41,0x41,0x3E},
    ['P' - ' '] = {0x7F,0x09,0x09,0x09,0x06},
    ['Q' - ' '] = {0x3E,0x41,0x51,0x21,0x5E},
    ['R' - ' '] = {0x7F,0x09,0x19,0x29,0x46},
    ['S' - ' '] = {0x46,0x49,0x49,0x49,0x31},
    ['T' - ' '] = {0x01,0x01,0x7F,0x01,0x01},
    ['U' - ' '] = {0x3F,0x40,0x40,0x40,0x3F},
    ['V' - ' '] = {0x1F,0x20,0x40,0x20,0x1F},
    ['W' - ' '] = {0x3F,0x40,0x38,0x40,0x3F},
    ['X' - ' '] = {0x63,0x14,0x08,0x14,0x63},
    ['Y' - ' '] = {0x07,0x08,0x70,0x08,0x07},
    ['Z' - ' '] = {0x61,0x51,0x49,0x45,0x43}
};

void ST7735_DrawChar(uint16_t x,
                     uint16_t y,
                     char ch,
                     uint16_t color,
                     uint16_t bg)
{
    if (x > ST7735_WIDTH - 6 ||
        y > ST7735_HEIGHT - 8)
    {
        return;
    }

    // Convert lowercase to uppercase
    if (ch >= 'a' && ch <= 'z')
    {
        ch = ch - 'a' + 'A';
    }

    // Replace unsupported characters
    if (!((ch >= 'A' && ch <= 'Z') ||
          (ch >= '0' && ch <= '9') ||
          ch == ' ' || ch == '.' ||
          ch == '*' || ch == ':' ||
          ch == '-' || ch == '!' ||
          ch == '?'))
    {
        ch = '?';
    }

    const uint8_t *bitmap = Font5x7[ch - ' '];

    // Character size: 6 x 8 pixels
    uint8_t buffer[6 * 8 * 2];

    uint16_t index = 0;

    for (uint8_t row = 0; row < 8; row++)
    {
        for (uint8_t col = 0; col < 6; col++)
        {
            uint16_t pixelColor = bg;

            if (col < 5 && row < 7)
            {
                if (bitmap[col] & (1U << row))
                {
                    pixelColor = color;
                }
            }

            buffer[index++] = pixelColor >> 8;
            buffer[index++] = pixelColor & 0xFF;
        }
    }

    ST7735_Select();

    ST7735_SetAddressWindow(x, y,
                            x + 5, y + 7);

    ST7735_WriteDataBuffer(buffer, sizeof(buffer));

    ST7735_Unselect();
}
void ST7735_DrawString(uint16_t x,
                       uint16_t y,
                       const char *str,
                       uint16_t color,
                       uint16_t bg)
{
    if (str == 0 || y > ST7735_HEIGHT - 8)
    {
        return;
    }

    while (*str != '\0')
    {
        if (x > ST7735_WIDTH - 6)
        {
            break;
        }

        ST7735_DrawChar(x, y, *str, color, bg);

        x += 6;
        str++;
    }
}

void ST7735_DrawImage(uint16_t x,
                      uint16_t y,
                      uint16_t w,
                      uint16_t h,
                      const uint8_t *pixels)
{
    // Check image boundaries
    if (pixels == 0 ||
        w == 0 || h == 0 ||
        x >= ST7735_WIDTH ||
        y >= ST7735_HEIGHT)
    {
        return;
    }

    if (w > ST7735_WIDTH - x ||
        h > ST7735_HEIGHT - y)
    {
        return;
    }

    ST7735_Select();

    ST7735_SetAddressWindow(x, y,
                            x + w - 1,
                            y + h - 1);

    // Data mode
    HAL_GPIO_WritePin(LCD_DC_GPIO_Port,
                      LCD_DC_Pin,
                      GPIO_PIN_SET);

    // Two bytes per pixel
    uint32_t size = (uint32_t)w * h * 2U;

    HAL_StatusTypeDef status;

    status = HAL_SPI_Transmit(&hspi1,
                             (uint8_t *)pixels,
                             (uint16_t)size,
                             1000);

    ST7735_Unselect();

    if (status != HAL_OK)
    {
        Error_Handler();
    }
}




