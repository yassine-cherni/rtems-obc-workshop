/*
 * Board access for the STM32F407 Discovery, built on the RTEMS BSP GPIO API.
 *
 *   LEDs:   PD12 green, PD13 orange, PD14 red, PD15 blue (active high)
 *   Button: PA0 USER button B1 (reads 1 while pressed)
 */
#ifndef LAB01_BOARD_H
#define LAB01_BOARD_H

#include <stdbool.h>
#include <stdint.h>

#define BOARD_LED_COUNT 4

/* Enable the GPIO clocks and configure the LED and button pins. */
void board_init(void);

/* Light the first "lit" LEDs (green, orange, red, blue) and switch off the rest. */
void board_leds_show(uint32_t lit);

/* True while the USER button is held down. */
bool board_button_pressed(void);

#endif
