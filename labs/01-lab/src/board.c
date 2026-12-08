/*
 * GPIO access through the arm/stm32f4 BSP (<bsp/io.h>).
 *
 * The BSP already knows how to switch on a GPIO port clock and how to program
 * MODER, OTYPER, OSPEEDR, PUPDR and AFR, so this file contains no register
 * addresses.
 */
#include <bsp.h>
#include <bsp/io.h>

#include "board.h"

#define PORT_A 0
#define PORT_D 3

#define BUTTON_PIN STM32F4_GPIO_PIN(PORT_A, 0)

static const int led_pins[BOARD_LED_COUNT] = {
  STM32F4_GPIO_PIN(PORT_D, 12),
  STM32F4_GPIO_PIN(PORT_D, 13),
  STM32F4_GPIO_PIN(PORT_D, 14),
  STM32F4_GPIO_PIN(PORT_D, 15)
};

void board_init(void)
{
  /* PD12 to PD15: push-pull outputs, initially low (LEDs off). */
  static const stm32f4_gpio_config leds = {
    .fields = {
      .pin_first = STM32F4_GPIO_PIN(PORT_D, 12),
      .pin_last = STM32F4_GPIO_PIN(PORT_D, 15),
      .mode = STM32F4_GPIO_MODE_OUTPUT,
      .otype = STM32F4_GPIO_OTYPE_PUSH_PULL,
      .ospeed = STM32F4_GPIO_OSPEED_2_MHZ,
      .pupd = STM32F4_GPIO_NO_PULL,
      .output = 0
    }
  };

  /* PA0: plain input, the board has an external pull-down on the button. */
  static const stm32f4_gpio_config button = {
    .fields = {
      .pin_first = BUTTON_PIN,
      .pin_last = BUTTON_PIN,
      .mode = STM32F4_GPIO_MODE_INPUT,
      .pupd = STM32F4_GPIO_NO_PULL
    }
  };

  stm32f4_gpio_set_config(&leds);
  stm32f4_gpio_set_config(&button);
}

void board_leds_show(uint32_t lit)
{
  int i;

  for (i = 0; i < BOARD_LED_COUNT; ++i) {
    stm32f4_gpio_set_output(led_pins[i], (uint32_t) i < lit);
  }
}

bool board_button_pressed(void)
{
  return stm32f4_gpio_get_input(BUTTON_PIN);
}
