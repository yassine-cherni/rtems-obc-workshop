#ifndef OBC_UART_LINK_H
#define OBC_UART_LINK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "obc_protocol.h"

void obc_uart_init(void);
bool obc_uart_send(
  uint8_t packet_type,
  uint16_t apid,
  uint8_t service,
  uint8_t subservice,
  const uint8_t *payload,
  uint16_t payload_length
);
/* Blocking receive. Returns false when a complete frame is invalid. */
bool obc_uart_receive(uint8_t *packet_buffer, size_t capacity, obc_packet_view *view);
uint32_t obc_uart_crc_errors(void);
uint32_t obc_uart_rx_errors(void);

#endif
