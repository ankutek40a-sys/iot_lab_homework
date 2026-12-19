/*
 * Sound.c
 *
 *  Created on: Dec 19, 2026
 *      Author: ADMIN
 */
#include "main.h"
#include "DAC.h"
#include "Sound.h"

#define SOUND_SAMPLE_RATE 8000U

// Sine table reused from Lab 6
static const uint8_t SinTable[64] =
{
    32, 35, 38, 41, 44, 46, 49, 51,
    54, 56, 58, 59, 61, 62, 62, 63,
    63, 63, 62, 62, 61, 59, 58, 56,
    54, 51, 49, 46, 44, 41, 38, 35,
    32, 28, 25, 22, 19, 17, 14, 12,
     9,  7,  5,  4,  2,  1,  1,  0,
     0,  0,  1,  1,  2,  4,  5,  7,
     9, 12, 14, 17, 19, 22, 25, 28
};

static volatile uint32_t phase = 0;
static volatile uint32_t phaseStep = 0;
static volatile uint32_t samplesRemaining = 0;
static volatile uint8_t playing = 0;

void Sound_Init(void)
{
    DAC_Init();

    phase = 0;
    phaseStep = 0;
    samplesRemaining = 0;
    playing = 0;

    DAC_Out(32U);
}

void Sound_Play(SoundEffect effect)
{
    uint32_t frequency;
    uint32_t durationMs;

    switch (effect)
    {
        case SOUND_FLAP:
            frequency = 800U;
            durationMs = 70U;
            break;

        case SOUND_SCORE:
            frequency = 1400U;
            durationMs = 120U;
            break;

        case SOUND_HIT:
            frequency = 300U;
            durationMs = 250U;
            break;

        default:
            return;
    }

    uint32_t newStep =
        (uint32_t)(((uint64_t)frequency << 32)
                   / SOUND_SAMPLE_RATE);

    uint32_t newCount =
        (SOUND_SAMPLE_RATE * durationMs) / 1000U;

    uint32_t primask = __get_PRIMASK();

    __disable_irq();

    phase = 0;
    phaseStep = newStep;
    samplesRemaining = newCount;
    playing = 1;

    __set_PRIMASK(primask);
}

void Sound_Stop(void)
{
    uint32_t primask = __get_PRIMASK();

    __disable_irq();

    playing = 0;
    samplesRemaining = 0;

    DAC_Out(32U);

    __set_PRIMASK(primask);
}

// Called by TIM2 ISR at 8000 Hz
void Sound_Tick(void)
{
    if (!playing)
    {
        return;
    }

    if (samplesRemaining == 0)
    {
        DAC_Out(32U);
        playing = 0;
        return;
    }

    DAC_Out(SinTable[phase >> 26]);

    phase += phaseStep;

    samplesRemaining--;
}

