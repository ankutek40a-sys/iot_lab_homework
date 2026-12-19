/*
 * DAC.c
 *
 *  Created on: Dec 19, 2026
 *      Author: ADMIN
 */
#include "main.h"
#include "DAC.h"

#define DAC_MASK  0xFC00U
#define DAC_SHIFT 10U

void DAC_Init(void)
{
    // GPIO initialized by CubeMX
    DAC_Out(0U);
}

void DAC_Out(uint32_t data)
{
    data &= 0x3FU;

    uint32_t setMask = data << DAC_SHIFT;

    uint32_t resetMask = DAC_MASK & ~setMask;

    GPIOB->BSRR = (resetMask << 16) | setMask;
}

