/*
 * SlidePot.c
 *
 *  Created on: Dec 18, 2026
 *      Author: ADMIN
 */
#include "SlidePot.h"
#include "adc.h"

static volatile uint8_t samplePending = 0;

static uint16_t rawValue = 0;

void SlidePot_Init(void)
{
    rawValue = 0;
    samplePending = 1;
}

// Called by TIM3 interrupt
void SlidePot_RequestSample(void)
{
    samplePending = 1;
}

// Called by main program
uint8_t SlidePot_Process(void)
{
    uint32_t primask = __get_PRIMASK();

    __disable_irq();

    uint8_t pending = samplePending;
    samplePending = 0;

    __set_PRIMASK(primask);

    if (pending == 0)
    {
        return 0;
    }

    rawValue = ADC_Average();

    return 1;
}

uint16_t SlidePot_GetRaw(void)
{
    return rawValue;
}

uint8_t SlidePot_GetPercent(void)
{
    return (uint8_t)(((uint32_t)rawValue * 100U
                       + 2047U) / 4095U);
}

