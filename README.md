# IoT Lab Homework

A collection of STM32-based IoT lab exercises from [Valvano](https://users.ece.utexas.edu/~valvano/Volume1/labs.html) for learning embedded programming. Each lab was developed with **STM32CubeIDE / STM32CubeMX**, **C**, the **STM32 HAL library**, and a few open-source libraries found on GitHub.

> This README is only a short summary. For more detailed explanations and the reasoning behind my design choices, see my weekly progress report slides (Vietnamese):
> [Google Slides](https://docs.google.com/presentation/d/1YPuxtM02O0CWDc4GCb5DM86VsOLfvX1zrCVpzRzVggM/edit?usp=sharing)

## Table of Contents

- [Lab 1: Parity Checker](#lab-1-parity-checker)
- [Lab 2: Function Practice and OLED Display](#lab-2-function-practice-and-oled-display)
- [Lab 3: LED Brightness Control](#lab-3-led-brightness-control)
- [Lab 5: Traffic Light Controller with OLED UI](#lab-5-traffic-light-controller-with-oled-ui)
- [Lab 6: Piano with DAC](#lab-6-piano-with-dac)
- [Lab 7: ST7735 Display and Number Conversion](#lab-7-st7735-display-and-number-conversion)
- [Lab 8: ADC and Position Display](#lab-8-adc-and-position-display)
- [Lab 9H: Potentiometer and IR Data Link](#lab-9h-potentiometer-and-ir-data-link)
- [Tools and Technologies](#tools-and-technologies)
- [Summary](#summary)
  
> **Note:** Lab 4 is not present in this repository.
---

## Lab 1: Parity Checker

### Goal

- Read three input buttons and determine whether the number of pressed inputs is odd or even.
- Write the parity function in ARM Cortex assembly.
- Use the result to switch an onboard LED.

### How it was done

1. Configured GPIO pins `PA3`, `PA4`, and `PA5` as digital inputs.
2. Read the button states in a loop.
3. Combined the readings into a single binary value.
4. Passed the value to a custom parity function written in assembly.
5. Used the result to turn the LED on or off with `HAL_GPIO_WritePin()`.

---

## Lab 2: Function Practice and OLED Display

### Goal

- Practice writing reusable C functions.
- Display text on an SSD1306 OLED screen.

### How it was done

1. Created an STM32 project and initialized I2C for the OLED module.
2. Used the [afiskon/stm32-ssd1306](https://github.com/afiskon/stm32-ssd1306) driver to send display commands and text.
3. Implemented the following functions:
   - `SayHello()`
   - `Distance()`
   - `OverLap()`

The program continuously prints "Hello!" on the OLED screen and demonstrates simple function-based logic.

---

## Lab 3: LED Brightness Control

### Goal

- Learn timer-based control and LED brightness modulation.
- Implement blinking and breathing effects.

### How it was done

1. Used `TIM2` as a timer interrupt source.
2. Configured a GPIO pin to drive the LED output.
3. Created a brightness variable that rises and falls smoothly to produce the breathing effect.
4. Added button-based logic to switch between **blinking** and **breathing** modes.
5. Implemented simple debouncing using state tracking and timing checks.

---

## Lab 5: Traffic Light Controller with OLED UI

### Goal

- Build a finite-state machine (FSM) simulation of a crossroad traffic light.
- Show the traffic light status on an OLED display.

> **Note:** The original lesson calls for physical LEDs for the traffic lights, but I chose an OLED screen because I think it is more intuitive.

### How it was done

Designed a state machine with the following phases:

| State | Description |
| --- | --- |
| **Go South** | South is green, all other roads are red |
| **Wait South** | South is yellow, all other roads are red |
| **Clear South** | All roads are red; waiting for the west/walk light to change |
| **Go West** | West is green, all other roads are red |
| **Wait West** | West is yellow, all other roads are red |
| **Clear West** | All roads are red; waiting for the south/walk light to change |
| **Go Walk** | Walk is green, all other roads are red |
| **Wait Walk** | Walk is yellow, all other roads are red |
| **Clear Walk** | All roads are red; waiting for the west/south light to change |

Implementation:

1. Read input signals from GPIO pins to determine which traffic direction is active.
2. Updated the light state and timer values according to the current FSM state.
3. Used SSD1306 functions to draw the crossroad and show the current light values and remaining time.

---

## Lab 6: Piano with DAC

### Goal

- Generate notes through a digital-to-analog converter (DAC).
- Use four buttons as musical keys.

### How it was done

1. Initialized the STM32F103 and keypad input.
2. Mapped each key to a predefined pitch.
3. Used timer-driven DAC output to generate the corresponding sound.
4. Stopped the sound when no key is pressed.

The implementation maps D4, F4, A4, and B4 to four button states.

---

## Lab 7: ST7735 Display and Number Conversion

### Goal

- Interface an STM32F401 board with a 1.8-inch ST7735 LCD over SPI.
- Practice converting integers to displayable text.

### How it was done

1. Initialized the ST7735 driver and SPI1.
2. Implemented `Dec2String()` to convert unsigned integers to decimal text.
3. Implemented `Fix2String()` to format fixed-point-style values.
4. Displayed test values for both conversion functions on the LCD.

---

## Lab 8: ADC and Position Display

### Goal

- Read an analog potentiometer through the ADC.
- Convert the ADC reading into a position in centimeters.
- Display the measured position on an ST7735 LCD.

### How it was done

1. Configured ADC1 and TIM3 on an STM32F103 board.
2. Used a timer interrupt to periodically average ADC samples.
3. Converted the ADC value to a position using `Convert()`.
4. Formatted the result and drew it on the ST7735 display.

---

## Lab 9H: Potentiometer and IR Data Link

### Goal

- Read a potentiometer on one STM32F401 board.
- Transmit the measured rotation value to a second board over an infrared data link.
- Decode and display both the local and received values.

### How it was done

1. Reused the ADC, timer, and ST7735 setup from Lab 8.
2. Sent a fixed-length frame over hardware USART through an IR LED.
3. Implemented software UART reception on PB7 using an EXTI edge trigger and TIM4 sampling.
4. Added frame headers and XOR checksums to validate received data.
5. Added an LCD status view for local rotation, received rotation, raw bytes, and error counters.

---

## Tools and Technologies

- **Microcontrollers:** STM32F103 "Blue Pill" and STM32F401 "Black Pill" boards.
- **IDE / configuration:** STM32CubeIDE and STM32CubeMX
- **Libraries:** STM32 HAL; [stm32-ssd1306](https://github.com/afiskon/stm32-ssd1306) for OLED displays
- **Displays:** SSD1306 OLED and ST7735 LCD
- **Peripherals:** GPIO, timers, ADC, DAC, SPI, USART, and infrared modules

---

## Summary

These projects provide hands-on practice with STM32 embedded development, from GPIO and timers to analog conversion, displays, audio output, and wireless-style data communication.
