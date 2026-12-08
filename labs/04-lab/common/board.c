#include <bsp.h>
#include <bsp/io.h>

#include "board.h"

#define PORT_A 0
#define PORT_D 3
#define USER_BUTTON STM32F4_GPIO_PIN(PORT_A, 0)

static const int led_pins[OBC_LED_COUNT] = {
  STM32F4_GPIO_PIN(PORT_D, 12),
  STM32F4_GPIO_PIN(PORT_D, 13),
  STM32F4_GPIO_PIN(PORT_D, 14),
  STM32F4_GPIO_PIN(PORT_D, 15)
};

void obc_board_init(void)
{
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
  static const stm32f4_gpio_config button = {
    .fields = {
      .pin_first = USER_BUTTON,
      .pin_last = USER_BUTTON,
      .mode = STM32F4_GPIO_MODE_INPUT,
      .pupd = STM32F4_GPIO_NO_PULL
    }
  };

  stm32f4_gpio_set_config(&leds);
  stm32f4_gpio_set_config(&button);
}

void obc_board_leds(uint8_t mask)
{
  unsigned i;
  for (i = 0; i < OBC_LED_COUNT; ++i) {
    stm32f4_gpio_set_output(led_pins[i], (mask >> i) & 1u);
  }
}

bool obc_board_user_pressed(void)
{
  return stm32f4_gpio_get_input(USER_BUTTON);
}
