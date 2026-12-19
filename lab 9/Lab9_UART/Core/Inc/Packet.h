/*
 * Packet.h
 *
 *  Created on: Dec 11, 2026
 *      Author: ADMIN
 */

#ifndef INC_PACKET_H_
#define INC_PACKET_H_

#include <stdint.h>

void Packet_Init(void);

uint8_t Packet_Feed(uint8_t data, uint32_t *position);

#endif /* INC_PACKET_H_ */
