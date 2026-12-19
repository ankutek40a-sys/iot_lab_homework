#include "UART1.h"
#include "usart.h"
#include "Fifo.h"

static uint8_t RxByte;

void UART1_OutChar(uint8_t data)
{
    while ((USART1->SR & USART_SR_TXE) == 0){
    }
    USART1->DR = data;
}

uint8_t UART1_StartReceive(void){
    return (HAL_UART_Receive_IT(&huart1,&RxByte, 1) == HAL_OK);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart){
    if (huart->Instance == USART1){
    	  Fifo_Put(RxByte);
    	  HAL_UART_Receive_IT(huart, &RxByte, 1);
    }
}

