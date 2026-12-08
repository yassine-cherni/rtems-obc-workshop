#ifndef OBC_PROTOCOL_H
#define OBC_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* CCSDS Space Packet APIDs used by this workshop. */
#define OBC_APID_HOUSEKEEPING 0x080u
#define OBC_APID_EVENT        0x081u
#define OBC_APID_TELECOMMAND  0x180u
#define OBC_APID_ACK          0x181u

#define OBC_PACKET_TYPE_TM 0u
#define OBC_PACKET_TYPE_TC 1u
#define OBC_MAX_PACKET_SIZE 128u
#define OBC_SECONDARY_HEADER_SIZE 6u
#define OBC_UART_SYNC_WORD 0x1ACFFC1Du
#define OBC_UART_FRAME_OVERHEAD 8u
#define OBC_MAX_FRAME_SIZE (OBC_MAX_PACKET_SIZE + OBC_UART_FRAME_OVERHEAD)

/*
 * Packet data begins with the workshop secondary header:
 *   timestamp_ms (32-bit big endian), service, subservice.
 * The 6-byte primary header is the CCSDS Space Packet primary header.
 */
typedef struct {
  uint8_t packet_type;
  uint16_t apid;
  uint16_t sequence_count;
  uint32_t timestamp_ms;
  uint8_t service;
  uint8_t subservice;
  const uint8_t *payload;
  uint16_t payload_length;
} obc_packet_view;

uint16_t obc_crc16_ccitt_false(const uint8_t *data, size_t length);

bool obc_packet_encode(
  uint8_t packet_type,
  uint16_t apid,
  uint16_t sequence_count,
  uint32_t timestamp_ms,
  uint8_t service,
  uint8_t subservice,
  const uint8_t *payload,
  uint16_t payload_length,
  uint8_t *packet,
  size_t packet_capacity,
  size_t *packet_length
);

bool obc_packet_decode(
  const uint8_t *packet,
  size_t packet_length,
  obc_packet_view *view
);

/*
 * Workshop UART transport envelope (not a CCSDS transfer frame):
 *   1ACFFC1D | packet_length:u16 | CCSDS packet | CRC-16:u16
 * CRC covers packet_length and packet bytes, but not the sync word.
 */
bool obc_uart_frame_encode(
  const uint8_t *packet,
  size_t packet_length,
  uint8_t *frame,
  size_t frame_capacity,
  size_t *frame_length
);

bool obc_uart_frame_decode(
  const uint8_t *frame,
  size_t frame_length,
  const uint8_t **packet,
  size_t *packet_length
);

#endif
