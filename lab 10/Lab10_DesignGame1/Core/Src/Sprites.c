/*
 * Sprites.c
 *
 *  Created on: Dec 19, 2026
 *      Author: ADMIN
 */
#include "Sprites.h"
#include "ST7735.h"

static const char BirdUpPixels[] =
    "................"
    ".....####......."
    "...##LLLL##....."
    "..#LBBBBWWW#...."
    ".#LBBBBBWKW##..."
    "##BBBBBBBWWOO#.."
    "#BBBBBBBBBOOO#.."
    ".#BBLLLLBBB##..."
    "..#BLLLBBB#....."
    "...###BB##......"
    "......##........"
    "................";

static const char BirdDownPixels[] =
    "................"
    ".....####......."
    "...##LLLL##....."
    "..#LBBBBWWW#...."
    ".#LBBBBBWKW##..."
    "##BBBBBBBWWOO#.."
    "#BBBBBBBBBOOO#.."
    ".#BB###BBBB##..."
    "..##LL#BBB#....."
    "...#LL#B##......"
    "....###........."
    "................";

static const char RockPixels[] =
    "..############.."
    ".#HHHHHHHHHHHH#."
    "#HGGGGGGGGGGGGH#"
    "#HGGYGGGGGGGGGH#"
    "#HGGYYGGGGGGGGH#"
    "#HGGGYYGGGGGGGH#"
    "#HGGGGYYGGGGGGH#"
    "#HGGGGGYYGGGGGH#"
    "#HGGGGGGYYGGGGH#"
    "#HGGGGGGGYYGGGH#"
    "#HGGGGGGGGYYGGH#"
    "#HGGGGGGGGGYGGH#"
    "#HGGGGGGGGGGGGH#"
    "#HGGGGGGGGGGGGH#"
    ".#HHHHHHHHHHHH#."
    "..############..";

const Sprite Sprite_BirdUp = {
    16, 12, BirdUpPixels
};

const Sprite Sprite_BirdDown = {
    16, 12, BirdDownPixels
};

const Sprite Sprite_Rock = {
    16, 16, RockPixels
};
uint8_t Sprite_GetPixel(const Sprite *sprite,
                        int16_t x, int16_t y,
                        uint16_t *color)
{
    if (x < 0 || y < 0 ||
        x >= sprite->width ||
        y >= sprite->height)
    {
        return 0;
    }

    char pixel = sprite->pixels[y * sprite->width + x];

    switch (pixel)
    {
        case '#': *color = 0x10E5; break;
        case 'B': *color = 0x24D4; break;
        case 'L': *color = 0x7F5D; break;
        case 'W': *color = 0xFFB9; break;
        case 'K': *color = 0x0042; break;
        case 'O': *color = 0xED09; break;
        case 'G': *color = 0x632C; break;
        case 'H': *color = 0xBDF7; break;
        case 'Y': *color = ST7735_YELLOW; break;

        default:
            return 0;
    }

    return 1;
}
void Sprite_Move(const Sprite *sprite,
                 int16_t oldX, int16_t oldY,
                 int16_t newX, int16_t newY,
                 uint16_t bg)
{
    // Dirty rectangle
    int16_t left = (oldX < newX) ? oldX : newX;
    int16_t top = (oldY < newY) ? oldY : newY;

    int16_t right =
        ((oldX > newX) ? oldX : newX) + sprite->width;

    int16_t bottom =
        ((oldY > newY) ? oldY : newY) + sprite->height;

    // Clip to LCD
    if (left < 0) left = 0;
    if (top < 0) top = 0;

    if (right > ST7735_WIDTH)
        right = ST7735_WIDTH;

    if (bottom > ST7735_HEIGHT)
        bottom = ST7735_HEIGHT;

    if (left >= right || top >= bottom)
        return;

    // Buffer: maximum 128 x 8 RGB565 pixels
    static uint8_t buffer[ST7735_WIDTH * 8 * 2];

    uint16_t width = right - left;

    for (int16_t y = top; y < bottom;)
    {
        uint16_t height =
            ((bottom - y) > 8) ? 8 : (bottom - y);

        uint16_t index = 0;

        for (uint16_t row = 0; row < height; row++)
        {
            for (uint16_t col = 0; col < width; col++)
            {
                uint16_t color = bg;

                int16_t localX = left + col - newX;
                int16_t localY = y + row - newY;

                Sprite_GetPixel(sprite,
                                localX, localY,
                                &color);

                buffer[index++] = color >> 8;
                buffer[index++] = color & 0xFF;
            }
        }

        ST7735_DrawImage(left, y,
                         width, height, buffer);

        y += height;
    }
}

