#ifndef OBC_BOARD_H
#define OBC_BOARD_H

#include <stdbool.h>
#include <stdint.h>

#define OBC_LED_COUNT 4u

void obc_board_init(void);
void obc_board_leds(uint8_t mask);
bool obc_board_user_pressed(void);

#endif
