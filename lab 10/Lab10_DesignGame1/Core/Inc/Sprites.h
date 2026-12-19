/*
 * Sprites.h
 *
 *  Created on: Dec 19, 2026
 *      Author: ADMIN
 */

#ifndef INC_SPRITES_H_
#define INC_SPRITES_H_

#include <stdint.h>

typedef struct
{
    uint8_t width;
    uint8_t height;
    const char *pixels;
} Sprite;

extern const Sprite Sprite_BirdUp;
extern const Sprite Sprite_BirdDown;
extern const Sprite Sprite_Rock;

uint8_t Sprite_GetPixel(const Sprite *sprite,
                        int16_t x, int16_t y,
                        uint16_t *color);

void Sprite_Move(const Sprite *sprite,
                 int16_t oldX, int16_t oldY,
                 int16_t newX, int16_t newY,
                 uint16_t bg);

#endif /* INC_SPRITES_H_ */
