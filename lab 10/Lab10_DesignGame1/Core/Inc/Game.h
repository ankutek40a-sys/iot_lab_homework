/*
 * Game.h
 *
 *  Created on: Dec 19, 2026
 *      Author: ADMIN
 */

#ifndef INC_GAME_H_
#define INC_GAME_H_

#include <stdint.h>

typedef enum
{
    GAME_READY,
    GAME_PLAYING,
    GAME_PAUSED,
    GAME_OVER
} GameState;

void Game_Init(void);
void Game_HandleButtons(uint8_t events);
void Game_Update(void);
void Game_SetSpeedFromADC(uint16_t raw);

#endif /* INC_GAME_H_ */
