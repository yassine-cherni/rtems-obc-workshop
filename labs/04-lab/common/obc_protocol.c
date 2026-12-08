#include "obc_protocol.h"

#define CCSDS_VERSION 0u
#define CCSDS_UNSEGMENTED 3u
#define CCSDS_PRIMARY_HEADER_SIZE 6u

static void put_u16_be(uint8_t *p, uint16_t value)
{
  p[0] = (uint8_t) (value >> 8);
  p[1] = (uint8_t) value;
}

static void put_u32_be(uint8_t *p, uint32_t value)
{
  p[0] = (uint8_t) (value >> 24);
  p[1] = (uint8_t) (value >> 16);
  p[2] = (uint8_t) (value >> 8);
  p[3] = (uint8_t) value;
}

static uint16_t get_u16_be(const uint8_t *p)
{
  return (uint16_t) (((uint16_t) p[0] << 8) | p[1]);
}

static uint32_t get_u32_be(const uint8_t *p)
{
  return ((uint32_t) p[0] << 24) |
         ((uint32_t) p[1] << 16) |
         ((uint32_t) p[2] << 8) |
         (uint32_t) p[3];
}

uint16_t obc_crc16_ccitt_false(const uint8_t *data, size_t length)
{
  uint16_t crc = 0xFFFFu;
  size_t i;

  for (i = 0; i < length; ++i) {
    unsigned bit;
    crc ^= (uint16_t) data[i] << 8;
    for (bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x8000u) != 0u ?
        (uint16_t) ((crc << 1) ^ 0x1021u) : (uint16_t) (crc << 1);
    }
  }

  return crc;
}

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
)
{
  size_t data_length = OBC_SECONDARY_HEADER_SIZE + payload_length;
  size_t total_length = CCSDS_PRIMARY_HEADER_SIZE + data_length;
  uint16_t first_word;
  uint16_t second_word;

  if (packet == NULL || packet_length == NULL ||
      (payload_length != 0u && payload == NULL) ||
      apid > 0x07FFu || sequence_count > 0x3FFFu ||
      packet_type > OBC_PACKET_TYPE_TC ||
      data_length == 0u || data_length > 65536u ||
      total_length > OBC_MAX_PACKET_SIZE ||
      packet_capacity < total_length) {
    return false;
  }

  first_word = (uint16_t) ((CCSDS_VERSION << 13) |
                           ((uint16_t) packet_type << 12) |
                           (1u << 11) | apid);
  second_word = (uint16_t) ((CCSDS_UNSEGMENTED << 14) | sequence_count);

  put_u16_be(&packet[0], first_word);
  put_u16_be(&packet[2], second_word);
  put_u16_be(&packet[4], (uint16_t) (data_length - 1u));
  put_u32_be(&packet[6], timestamp_ms);
  packet[10] = service;
  packet[11] = subservice;
  if (payload_length != 0u) {
    size_t i;
    for (i = 0; i < payload_length; ++i) {
      packet[12u + i] = payload[i];
    }
  }

  *packet_length = total_length;
  return true;
}

bool obc_packet_decode(
  const uint8_t *packet,
  size_t packet_length,
  obc_packet_view *view
)
{
  uint16_t first_word;
  uint16_t second_word;
  uint16_t data_length;

  if (packet == NULL || view == NULL ||
      packet_length < CCSDS_PRIMARY_HEADER_SIZE + OBC_SECONDARY_HEADER_SIZE ||
      packet_length > OBC_MAX_PACKET_SIZE) {
    return false;
  }

  first_word = get_u16_be(&packet[0]);
  second_word = get_u16_be(&packet[2]);
  data_length = (uint16_t) (get_u16_be(&packet[4]) + 1u);

  if (((first_word >> 13) & 0x7u) != CCSDS_VERSION ||
      ((first_word >> 11) & 0x1u) == 0u ||
      (size_t) data_length + CCSDS_PRIMARY_HEADER_SIZE != packet_length) {
    return false;
  }

  view->packet_type = (uint8_t) ((first_word >> 12) & 0x1u);
  view->apid = (uint16_t) (first_word & 0x07FFu);
  view->sequence_count = (uint16_t) (second_word & 0x3FFFu);
  view->timestamp_ms = get_u32_be(&packet[6]);
  view->service = packet[10];
  view->subservice = packet[11];
  view->payload = &packet[12];
  view->payload_length = (uint16_t) (data_length - OBC_SECONDARY_HEADER_SIZE);
  return true;
}

bool obc_uart_frame_encode(
  const uint8_t *packet,
  size_t packet_length,
  uint8_t *frame,
  size_t frame_capacity,
  size_t *frame_length
)
{
  uint16_t crc;
  size_t i;
  size_t total = 4u + 2u + packet_length + 2u;

  if (packet == NULL || frame == NULL || frame_length == NULL ||
      packet_length < CCSDS_PRIMARY_HEADER_SIZE + OBC_SECONDARY_HEADER_SIZE ||
      packet_length > OBC_MAX_PACKET_SIZE || frame_capacity < total) {
    return false;
  }

  frame[0] = 0x1Au;
  frame[1] = 0xCFu;
  frame[2] = 0xFCu;
  frame[3] = 0x1Du;
  put_u16_be(&frame[4], (uint16_t) packet_length);
  for (i = 0; i < packet_length; ++i) {
    frame[6u + i] = packet[i];
  }
  crc = obc_crc16_ccitt_false(&frame[4], 2u + packet_length);
  put_u16_be(&frame[6u + packet_length], crc);
  *frame_length = total;
  return true;
}

bool obc_uart_frame_decode(
  const uint8_t *frame,
  size_t frame_length,
  const uint8_t **packet,
  size_t *packet_length
)
{
  uint16_t length;
  uint16_t expected_crc;
  uint16_t actual_crc;

  if (frame == NULL || packet == NULL || packet_length == NULL ||
      frame_length < OBC_UART_FRAME_OVERHEAD ||
      frame[0] != 0x1Au || frame[1] != 0xCFu ||
      frame[2] != 0xFCu || frame[3] != 0x1Du) {
    return false;
  }

  length = get_u16_be(&frame[4]);
  if (length > OBC_MAX_PACKET_SIZE ||
      frame_length != (size_t) length + OBC_UART_FRAME_OVERHEAD) {
    return false;
  }

  expected_crc = get_u16_be(&frame[6u + length]);
  actual_crc = obc_crc16_ccitt_false(&frame[4], 2u + length);
  if (expected_crc != actual_crc) {
    return false;
  }

  *packet = &frame[6];
  *packet_length = length;
  return true;
}
