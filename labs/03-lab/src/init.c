/*
 * Lab 03: a first packet-oriented OBC.
 *
 * The console UART carries binary workshop frames.  Do not connect picocom:
 * use tools/obc_console.py on the host to send commands and decode telemetry.
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <rtems.h>

#include "board.h"
#include "obc_protocol.h"
#include "uart_link.h"

#define TASK_RX_PRIORITY 2
#define TASK_TX_PRIORITY 3

static volatile uint32_t rx_good;
static volatile uint32_t command_count;
static volatile uint8_t led_mask;

static void require_success(rtems_status_code sc)
{
  if (sc != RTEMS_SUCCESSFUL) {
    rtems_fatal(RTEMS_FATAL_SOURCE_APPLICATION, sc);
  }
}

static void send_ack(uint16_t command_sequence, uint8_t status)
{
  uint8_t payload[3];
  payload[0] = status;
  payload[1] = (uint8_t) (command_sequence >> 8);
  payload[2] = (uint8_t) command_sequence;
  (void) obc_uart_send(OBC_PACKET_TYPE_TM, OBC_APID_ACK, 1u, 7u,
                       payload, sizeof(payload));
}

static void command_task(rtems_task_argument arg)
{
  uint8_t packet_buffer[OBC_MAX_PACKET_SIZE];
  obc_packet_view packet;
  (void) arg;

  for (;;) {
    if (!obc_uart_receive(packet_buffer, sizeof(packet_buffer), &packet)) {
      continue;
    }
    ++rx_good;

    if (packet.packet_type != OBC_PACKET_TYPE_TC ||
        packet.apid != OBC_APID_TELECOMMAND) {
      send_ack(packet.sequence_count, 1u);
      continue;
    }

    ++command_count;
    if (packet.service == 1u && packet.subservice == 2u) {
      /* Ping: the acknowledgement is the response. */
      send_ack(packet.sequence_count, 0u);
    } else if (packet.service == 1u && packet.subservice == 1u &&
               packet.payload_length >= 1u) {
      led_mask = packet.payload[0] & 0x0Fu;
      obc_board_leds(led_mask);
      send_ack(packet.sequence_count, 0u);
    } else {
      send_ack(packet.sequence_count, 2u);
    }
  }
}

static void housekeeping_task(rtems_task_argument arg)
{
  uint8_t payload[24];
  (void) arg;

  for (;;) {
    uint32_t uptime_ms = rtems_clock_get_ticks_since_boot();
    uint32_t crc_errors = obc_uart_crc_errors();
    uint32_t rx_errors = obc_uart_rx_errors();

    /* Housekeeping payload, all multi-byte values in network byte order. */
    payload[0] = (uint8_t) (uptime_ms >> 24);
    payload[1] = (uint8_t) (uptime_ms >> 16);
    payload[2] = (uint8_t) (uptime_ms >> 8);
    payload[3] = (uint8_t) uptime_ms;
    payload[4] = (uint8_t) (rx_good >> 24);
    payload[5] = (uint8_t) (rx_good >> 16);
    payload[6] = (uint8_t) (rx_good >> 8);
    payload[7] = (uint8_t) rx_good;
    payload[8] = (uint8_t) (crc_errors >> 24);
    payload[9] = (uint8_t) (crc_errors >> 16);
    payload[10] = (uint8_t) (crc_errors >> 8);
    payload[11] = (uint8_t) crc_errors;
    payload[12] = (uint8_t) (command_count >> 24);
    payload[13] = (uint8_t) (command_count >> 16);
    payload[14] = (uint8_t) (command_count >> 8);
    payload[15] = (uint8_t) command_count;
    payload[16] = led_mask;
    payload[17] = 0u; /* safe_mode */
    payload[18] = 0u; /* boot_count high */
    payload[19] = 1u; /* boot_count low */
    payload[20] = 0u; /* watchdog_resets high */
    payload[21] = 0u; /* watchdog_resets low */
    payload[22] = 0u; /* fault_count high */
    payload[23] = 0u; /* fault_count low */
    (void) rx_errors; /* available for an expanded HK schema */

    (void) obc_uart_send(OBC_PACKET_TYPE_TM, OBC_APID_HOUSEKEEPING,
                         3u, 25u, payload, sizeof(payload));
    require_success(rtems_task_wake_after(RTEMS_MILLISECONDS_TO_TICKS(1000)));
  }
}

rtems_task Init(rtems_task_argument ignored)
{
  rtems_id task_id;
  (void) ignored;

  obc_board_init();
  obc_board_leds(0u);
  obc_uart_init();

  require_success(rtems_task_create(rtems_build_name('C','M','D',' '),
    TASK_RX_PRIORITY, RTEMS_MINIMUM_STACK_SIZE, RTEMS_DEFAULT_MODES,
    RTEMS_DEFAULT_ATTRIBUTES, &task_id));
  require_success(rtems_task_start(task_id, command_task, 0));

  require_success(rtems_task_create(rtems_build_name('H','K',' ',' '),
    TASK_TX_PRIORITY, RTEMS_MINIMUM_STACK_SIZE, RTEMS_DEFAULT_MODES,
    RTEMS_DEFAULT_ATTRIBUTES, &task_id));
  require_success(rtems_task_start(task_id, housekeeping_task, 0));
  rtems_task_exit();
}

#define CONFIGURE_APPLICATION_NEEDS_CLOCK_DRIVER
#define CONFIGURE_APPLICATION_NEEDS_CONSOLE_DRIVER
#define CONFIGURE_MICROSECONDS_PER_TICK 1000
#define CONFIGURE_INIT_TASK_PRIORITY 10
#define CONFIGURE_MAXIMUM_TASKS 3
#define CONFIGURE_MAXIMUM_SEMAPHORES 1
#define CONFIGURE_RTEMS_INIT_TASKS_TABLE
#define CONFIGURE_INIT
#include <rtems/confdefs.h>
