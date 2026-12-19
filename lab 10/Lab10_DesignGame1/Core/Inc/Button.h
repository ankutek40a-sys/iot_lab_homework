/*
 * Button.h
 *
 *  Created on: Dec 19, 2026
 *      Author: ADMIN
 */

#ifndef INC_BUTTON_H_
#define INC_BUTTON_H_

#include <stdint.h>

#define BUTTON_FLAP_EVENT   (1U << 0)
#define BUTTON_PAUSE_EVENT  (1U << 1)

void Button_Init(void);
void Button_Scan1ms(void);

uint8_t Button_GetEvents(void);

#endif /* INC_BUTTON_H_ */
