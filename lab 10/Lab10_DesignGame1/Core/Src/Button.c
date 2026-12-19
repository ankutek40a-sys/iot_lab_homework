/*
 * Button.c
 *
 *  Created on: Dec 19, 2026
 *      Author: ADMIN
 */
#include "Button.h"
#include "main.h"

#define DEBOUNCE_MS 15U

typedef struct
{
    uint8_t stablePressed;
    uint8_t counter;
} ButtonState;

static ButtonState flapButton;
static ButtonState pauseButton;

static volatile uint8_t pendingEvents = 0;
static volatile uint8_t initialized = 0;

void Button_Init(void)
{
    flapButton.stablePressed =
        (HAL_GPIO_ReadPin(BTN_FLAP_GPIO_Port,
                         BTN_FLAP_Pin) == GPIO_PIN_RESET);

    pauseButton.stablePressed =
        (HAL_GPIO_ReadPin(BTN_PAUSE_GPIO_Port,
                         BTN_PAUSE_Pin) == GPIO_PIN_RESET);

    flapButton.counter = 0;
    pauseButton.counter = 0;

    pendingEvents = 0;

    initialized = 1;
}

static void Button_Update(ButtonState *button,
                          uint8_t pressed,
                          uint8_t eventMask)
{
    if (pressed == button->stablePressed)
    {
        button->counter = 0;
    }
    else
    {
        button->counter++;

        if (button->counter >= DEBOUNCE_MS)
        {
            button->stablePressed = pressed;
            button->counter = 0;

            if (pressed)
            {
                pendingEvents |= eventMask;
            }
        }
    }
}

void Button_Scan1ms(void)
{
    if (!initialized)
    {
        return;
    }

    uint8_t flapPressed =
        (HAL_GPIO_ReadPin(BTN_FLAP_GPIO_Port,
                         BTN_FLAP_Pin) == GPIO_PIN_RESET);

    uint8_t pausePressed =
        (HAL_GPIO_ReadPin(BTN_PAUSE_GPIO_Port,
                         BTN_PAUSE_Pin) == GPIO_PIN_RESET);

    Button_Update(&flapButton,
                  flapPressed,
                  BUTTON_FLAP_EVENT);

    Button_Update(&pauseButton,
                  pausePressed,
                  BUTTON_PAUSE_EVENT);
}

uint8_t Button_GetEvents(void)
{
    uint32_t primask = __get_PRIMASK();

    __disable_irq();

    uint8_t events = pendingEvents;
    pendingEvents = 0;

    __set_PRIMASK(primask);

    return events;
}

