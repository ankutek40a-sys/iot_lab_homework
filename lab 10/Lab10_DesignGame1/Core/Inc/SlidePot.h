/*
 * SlidePot.h
 *
 *  Created on: Dec 18, 2026
 *      Author: ADMIN
 */

#ifndef INC_SLIDEPOT_H_
#define INC_SLIDEPOT_H_
#include <stdint.h>

void SlidePot_Init(void);
void SlidePot_RequestSample(void);
uint8_t SlidePot_Process(void);

uint16_t SlidePot_GetRaw(void);
uint8_t SlidePot_GetPercent(void);

#endif /* INC_SLIDEPOT_H_ */
