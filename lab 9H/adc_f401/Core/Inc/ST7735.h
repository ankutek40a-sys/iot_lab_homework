/*
 * ST7735.h
 *
 *  Created on: Nov 28, 2026
 *      Author: ADMIN
 */

#ifndef INC_ST7735_H_
#define INC_ST7735_H_

#include <stdint.h>

#define ST7735_RES_GPIO_Port  GPIO_RST_GPIO_Port
#define ST7735_RES_Pin        GPIO_RST_Pin
#define ST7735_DC_GPIO_Port   GPIO_DC_GPIO_Port
#define ST7735_DC_Pin         GPIO_DC_Pin
#define ST7735_CS_GPIO_Port   GPIO_CS_GPIO_Port
#define ST7735_CS_Pin         GPIO_CS_Pin


#define ST7735_WIDTH   128
#define ST7735_HEIGHT  160
#define ST7735_BLACK   0x0000
#define ST7735_WHITE   0xFFFF
#define ST7735_RED     0xF800
#define ST7735_GREEN   0x07E0
#define ST7735_BLUE    0x001F
#define ST7735_YELLOW  0xFFE0
#define ST7735_CYAN    0x07FF
#define ST7735_MAGENTA 0xF81F

void ST7735_Select(void);
void ST7735_Unselect(void);

void SPIOutCommand(uint8_t command);
void SPIOutData(uint8_t data);

void ST7735_Init(void);
void ST7735_FillScreen(uint16_t color);
void ST7735_DrawPixel(uint16_t x,
                      uint16_t y,
                      uint16_t color);

void ST7735_FillRect(uint16_t x,
                     uint16_t y,
                     uint16_t w,
                     uint16_t h,
                     uint16_t color);
void ST7735_DrawChar(uint16_t x,
                     uint16_t y,
                     char ch,
                     uint16_t color,
                     uint16_t bg);

void ST7735_DrawString(uint16_t x,
                       uint16_t y,
                       const char *str,
                       uint16_t color,
                       uint16_t bg);
void ST7735_DrawImage(uint16_t x,
                      uint16_t y,
                      uint16_t w,
                      uint16_t h,
                      const uint8_t *pixels);
#endif /* INC_ST7735_H_ */
