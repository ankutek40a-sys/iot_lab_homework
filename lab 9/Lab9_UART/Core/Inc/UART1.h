/*
 * UART1.h
 *
 *  Created on: Dec 11, 2026
 *      Author: ADMIN
 */

#ifndef INC_UART1_H_
#define INC_UART1_H_

#include <stdint.h>

void UART1_OutChar(uint8_t data);

uint8_t UART1_StartReceive(void);
#endif /* INC_UART1_H_ */
