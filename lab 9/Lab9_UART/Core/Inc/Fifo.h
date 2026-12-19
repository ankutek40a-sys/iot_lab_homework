/*
 * Fifo.h
 *
 *  Created on: Dec 11, 2026
 *      Author: ADMIN
 */

#ifndef INC_FIFO_H_
#define INC_FIFO_H_

#include <stdint.h>

void Fifo_Init(void);

uint8_t Fifo_Put(uint8_t data);

uint8_t Fifo_Get(uint8_t *data);

#endif /* INC_FIFO_H_ */
