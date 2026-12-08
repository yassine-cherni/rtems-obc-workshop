#include <stdio.h>
#include <rtems.h>

#include "uart_link.h"

static rtems_id tx_mutex;
static uint16_t tx_sequence;
static volatile uint32_t crc_errors;
static volatile uint32_t rx_errors;

static void require_success(rtems_status_code sc)
{
  if (sc != RTEMS_SUCCESSFUL) {
    rtems_fatal(RTEMS_FATAL_SOURCE_APPLICATION, sc);
  }
}

void obc_uart_init(void)
{
  rtems_status_code sc;
  setvbuf(stdin, NULL, _IONBF, 0);
  setvbuf(stdout, NULL, _IONBF, 0);
  sc = rtems_semaphore_create(
    rtems_build_name('U', 'T', 'X', ' '),
    1,
    RTEMS_BINARY_SEMAPHORE | RTEMS_PRIORITY | RTEMS_INHERIT_PRIORITY,
    0,
    &tx_mutex
  );
  require_success(sc);
}

bool obc_uart_send(
  uint8_t packet_type,
  uint16_t apid,
  uint8_t service,
  uint8_t subservice,
  const uint8_t *payload,
  uint16_t payload_length
)
{
  uint8_t packet[OBC_MAX_PACKET_SIZE];
  uint8_t frame[OBC_MAX_FRAME_SIZE];
  size_t packet_length = 0;
  size_t frame_length = 0;
  rtems_status_code sc;
  bool ok;

  sc = rtems_semaphore_obtain(tx_mutex, RTEMS_WAIT, RTEMS_NO_TIMEOUT);
  require_success(sc);
  ok = obc_packet_encode(
    packet_type, apid, tx_sequence, rtems_clock_get_ticks_since_boot(),
    service, subservice, payload, payload_length,
    packet, sizeof(packet), &packet_length
  );
  if (ok) {
    ok = obc_uart_frame_encode(
      packet, packet_length, frame, sizeof(frame), &frame_length
    );
  }
  if (ok) {
    ok = fwrite(frame, 1, frame_length, stdout) == frame_length;
    (void) fflush(stdout);
    ++tx_sequence;
  }
  sc = rtems_semaphore_release(tx_mutex);
  require_success(sc);
  return ok;
}

static int read_byte(void)
{
  int c;
  do {
    c = fgetc(stdin);
  } while (c == EOF);
  return c & 0xFF;
}

bool obc_uart_receive(uint8_t *packet_buffer, size_t capacity, obc_packet_view *view)
{
  static const uint8_t sync[4] = { 0x1Au, 0xCFu, 0xFCu, 0x1Du };
  uint32_t window = 0;
  uint8_t frame[OBC_MAX_FRAME_SIZE];
  uint16_t packet_length;
  uint16_t received_crc;
  uint16_t calculated_crc;
  size_t i;

  if (packet_buffer == NULL || view == NULL || capacity < OBC_MAX_PACKET_SIZE) {
    ++rx_errors;
    return false;
  }

  while (window != OBC_UART_SYNC_WORD) {
    window = (window << 8) | (uint32_t) read_byte();
  }

  frame[0] = sync[0];
  frame[1] = sync[1];
  frame[2] = sync[2];
  frame[3] = sync[3];
  frame[4] = (uint8_t) read_byte();
  frame[5] = (uint8_t) read_byte();
  packet_length = (uint16_t) (((uint16_t) frame[4] << 8) | frame[5]);

  if (packet_length > OBC_MAX_PACKET_SIZE ||
      packet_length < 12u ||
      (size_t) packet_length + OBC_UART_FRAME_OVERHEAD > sizeof(frame)) {
    ++rx_errors;
    return false;
  }

  for (i = 0; i < packet_length + 2u; ++i) {
    frame[6u + i] = (uint8_t) read_byte();
  }
  received_crc = (uint16_t) (((uint16_t) frame[6u + packet_length] << 8) |
                             frame[7u + packet_length]);
  calculated_crc = obc_crc16_ccitt_false(&frame[4], 2u + packet_length);
  if (received_crc != calculated_crc) {
    ++crc_errors;
    return false;
  }

  for (i = 0; i < packet_length; ++i) {
    packet_buffer[i] = frame[6u + i];
  }
  if (!obc_packet_decode(packet_buffer, packet_length, view)) {
    ++rx_errors;
    return false;
  }
  return true;
}

uint32_t obc_uart_crc_errors(void)
{
  return crc_errors;
}

uint32_t obc_uart_rx_errors(void)
{
  return rx_errors;
}
