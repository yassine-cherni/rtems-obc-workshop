/*
 * Lab 04: a small FDIR exercise for the STM32F407.
 *
 * A health worker updates a heartbeat.  A supervisor refreshes the STM32
 * independent watchdog only when that heartbeat advances.  A telecommand can
 * deliberately stop the worker heartbeat.  The IWDG then resets the MCU.
 * Boot/reset counters and a safe-mode latch live in the BSP .noinit section.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <rtems.h>

#include "board.h"
#include "obc_protocol.h"
#include "uart_link.h"

#define RCC_CSR_ADDRESS 0x40023874u
#define RCC_CSR_IWDGRSTF (1u << 29)
#define RCC_CSR_RMVF     (1u << 24)

#define IWDG_KR_ADDRESS  0x40003000u
#define IWDG_PR_ADDRESS  0x40003004u
#define IWDG_RLR_ADDRESS 0x40003008u
#define IWDG_SR_ADDRESS  0x4000300Cu

#define IWDG_START_KEY   0xCCCCu
#define IWDG_REFRESH_KEY 0xAAAAu
#define IWDG_WRITE_KEY   0x5555u
#define IWDG_PRESCALER_64 4u
#define IWDG_RELOAD_2S   999u

#define TASK_SUPERVISOR_PRIORITY 1
#define TASK_COMMAND_PRIORITY    2
#define TASK_TELEMETRY_PRIORITY  3
#define TASK_WORKER_PRIORITY     4

#define OBC_MAGIC 0x4F424346u

typedef struct {
  uint32_t magic;
  uint32_t boot_count;
  uint32_t watchdog_resets;
  uint32_t fault_count;
  uint32_t safe_latched;
} retained_state;

/* RTEMS STM32F4 BSP linker script provides a .noinit RAM section. */
static retained_state retained __attribute__((section(".noinit")));

static volatile uint32_t worker_heartbeat;
static volatile uint32_t rx_good;
static volatile uint32_t command_count;
static volatile uint8_t led_mask;
static volatile bool inject_worker_stall;
static volatile bool safe_mode;
static uint32_t reset_flags;

static volatile uint32_t * const rcc_csr =
  (volatile uint32_t *) RCC_CSR_ADDRESS;
static volatile uint32_t * const iwdg_kr =
  (volatile uint32_t *) IWDG_KR_ADDRESS;
static volatile uint32_t * const iwdg_pr =
  (volatile uint32_t *) IWDG_PR_ADDRESS;
static volatile uint32_t * const iwdg_rlr =
  (volatile uint32_t *) IWDG_RLR_ADDRESS;
static volatile uint32_t * const iwdg_sr =
  (volatile uint32_t *) IWDG_SR_ADDRESS;

static void require_success(rtems_status_code sc)
{
  if (sc != RTEMS_SUCCESSFUL) {
    rtems_fatal(RTEMS_FATAL_SOURCE_APPLICATION, sc);
  }
}

static void iwdg_start(void)
{
  volatile uint32_t timeout;
  *iwdg_kr = IWDG_WRITE_KEY;
  *iwdg_pr = IWDG_PRESCALER_64;
  *iwdg_rlr = IWDG_RELOAD_2S;

  /* Wait for the prescaler/reload update; never spin forever on an error. */
  for (timeout = 0; timeout < 1000000u; ++timeout) {
    if ((*iwdg_sr & 0x7u) == 0u) {
      break;
    }
  }
  *iwdg_kr = IWDG_REFRESH_KEY;
  *iwdg_kr = IWDG_START_KEY;
}

static void iwdg_refresh(void)
{
  *iwdg_kr = IWDG_REFRESH_KEY;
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
      send_ack(packet.sequence_count, 0u);
      continue;
    }

    if (packet.service == 1u && packet.subservice == 4u &&
        packet.payload_length >= 1u && packet.payload[0] == 0xA5u) {
      if (safe_mode) {
        send_ack(packet.sequence_count, 3u);
      } else {
        inject_worker_stall = true;
        send_ack(packet.sequence_count, 0u);
      }
      continue;
    }

    if (packet.service == 1u && packet.subservice == 5u &&
        packet.payload_length >= 1u && packet.payload[0] == 0xA5u) {
      retained.safe_latched = 0u;
      safe_mode = false;
      led_mask = 0x01u;
      obc_board_leds(led_mask);
      send_ack(packet.sequence_count, 0u);
      continue;
    }

    if (packet.service == 1u && packet.subservice == 1u &&
        packet.payload_length >= 1u && !safe_mode) {
      led_mask = packet.payload[0] & 0x0Fu;
      obc_board_leds(led_mask);
      send_ack(packet.sequence_count, 0u);
      continue;
    }

    send_ack(packet.sequence_count, 2u);
  }
}

static void health_worker_task(rtems_task_argument arg)
{
  (void) arg;
  for (;;) {
    if (!inject_worker_stall) {
      ++worker_heartbeat;
    }
    require_success(rtems_task_wake_after(RTEMS_MILLISECONDS_TO_TICKS(100)));
  }
}

static void watchdog_supervisor_task(rtems_task_argument arg)
{
  uint32_t previous_heartbeat = worker_heartbeat;
  (void) arg;

  for (;;) {
    require_success(rtems_task_wake_after(RTEMS_MILLISECONDS_TO_TICKS(200)));
    if (worker_heartbeat != previous_heartbeat) {
      previous_heartbeat = worker_heartbeat;
      iwdg_refresh();
    } else {
      if (retained.safe_latched == 0u) {
        retained.safe_latched = 1u;
        ++retained.fault_count;
      }
      safe_mode = true;
      led_mask = 0x04u; /* red LED: supervisor has stopped feeding the IWDG */
      obc_board_leds(led_mask);
      /* Intentionally do not refresh.  The independent watchdog will reset. */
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
    uint32_t good = rx_good;
    uint32_t commands = command_count;

    payload[0] = (uint8_t) (uptime_ms >> 24);
    payload[1] = (uint8_t) (uptime_ms >> 16);
    payload[2] = (uint8_t) (uptime_ms >> 8);
    payload[3] = (uint8_t) uptime_ms;
    payload[4] = (uint8_t) (good >> 24);
    payload[5] = (uint8_t) (good >> 16);
    payload[6] = (uint8_t) (good >> 8);
    payload[7] = (uint8_t) good;
    payload[8] = (uint8_t) (crc_errors >> 24);
    payload[9] = (uint8_t) (crc_errors >> 16);
    payload[10] = (uint8_t) (crc_errors >> 8);
    payload[11] = (uint8_t) crc_errors;
    payload[12] = (uint8_t) (commands >> 24);
    payload[13] = (uint8_t) (commands >> 16);
    payload[14] = (uint8_t) (commands >> 8);
    payload[15] = (uint8_t) commands;
    payload[16] = led_mask;
    payload[17] = safe_mode ? 1u : 0u;
    payload[18] = (uint8_t) (retained.boot_count >> 8);
    payload[19] = (uint8_t) retained.boot_count;
    payload[20] = (uint8_t) (retained.watchdog_resets >> 8);
    payload[21] = (uint8_t) retained.watchdog_resets;
    payload[22] = (uint8_t) (retained.fault_count >> 8);
    payload[23] = (uint8_t) retained.fault_count;
    (void) rx_errors; /* kept available for a later expanded HK schema */

    (void) obc_uart_send(OBC_PACKET_TYPE_TM, OBC_APID_HOUSEKEEPING,
                         3u, 25u, payload, sizeof(payload));
    require_success(rtems_task_wake_after(RTEMS_MILLISECONDS_TO_TICKS(1000)));
  }
}

rtems_task Init(rtems_task_argument ignored)
{
  rtems_id task_id;
  (void) ignored;

  reset_flags = *rcc_csr;
  if (retained.magic != OBC_MAGIC) {
    memset(&retained, 0, sizeof(retained));
    retained.magic = OBC_MAGIC;
  }
  ++retained.boot_count;
  if ((reset_flags & RCC_CSR_IWDGRSTF) != 0u) {
    ++retained.watchdog_resets;
    retained.safe_latched = 1u;
  }
  *rcc_csr |= RCC_CSR_RMVF;

  safe_mode = retained.safe_latched != 0u;
  led_mask = safe_mode ? 0x08u : 0x01u;
  obc_board_init();
  obc_board_leds(led_mask);
  obc_uart_init();
  iwdg_start();

  /* Emit a boot/reset event before creating the background tasks. */
  {
    uint8_t event_payload[8];
    event_payload[0] = (uint8_t) (reset_flags >> 24);
    event_payload[1] = (uint8_t) (reset_flags >> 16);
    event_payload[2] = (uint8_t) (reset_flags >> 8);
    event_payload[3] = (uint8_t) reset_flags;
    event_payload[4] = safe_mode ? 1u : 0u;
    event_payload[5] = (uint8_t) retained.boot_count;
    event_payload[6] = (uint8_t) retained.watchdog_resets;
    event_payload[7] = (uint8_t) retained.fault_count;
    (void) obc_uart_send(OBC_PACKET_TYPE_TM, OBC_APID_EVENT, 3u, 1u,
                         event_payload, sizeof(event_payload));
  }

  require_success(rtems_task_create(rtems_build_name('C','M','D',' '),
    TASK_COMMAND_PRIORITY, RTEMS_MINIMUM_STACK_SIZE, RTEMS_DEFAULT_MODES,
    RTEMS_DEFAULT_ATTRIBUTES, &task_id));
  require_success(rtems_task_start(task_id, command_task, 0));

  require_success(rtems_task_create(rtems_build_name('H','K',' ',' '),
    TASK_TELEMETRY_PRIORITY, RTEMS_MINIMUM_STACK_SIZE, RTEMS_DEFAULT_MODES,
    RTEMS_DEFAULT_ATTRIBUTES, &task_id));
  require_success(rtems_task_start(task_id, housekeeping_task, 0));

  require_success(rtems_task_create(rtems_build_name('H','L','T','H'),
    TASK_WORKER_PRIORITY, RTEMS_MINIMUM_STACK_SIZE, RTEMS_DEFAULT_MODES,
    RTEMS_DEFAULT_ATTRIBUTES, &task_id));
  require_success(rtems_task_start(task_id, health_worker_task, 0));

  require_success(rtems_task_create(rtems_build_name('W','D','O','G'),
    TASK_SUPERVISOR_PRIORITY, RTEMS_MINIMUM_STACK_SIZE, RTEMS_DEFAULT_MODES,
    RTEMS_DEFAULT_ATTRIBUTES, &task_id));
  require_success(rtems_task_start(task_id, watchdog_supervisor_task, 0));
  rtems_task_exit();
}

#define CONFIGURE_APPLICATION_NEEDS_CLOCK_DRIVER
#define CONFIGURE_APPLICATION_NEEDS_CONSOLE_DRIVER
#define CONFIGURE_MICROSECONDS_PER_TICK 1000
#define CONFIGURE_INIT_TASK_PRIORITY 10
#define CONFIGURE_MAXIMUM_TASKS 5
#define CONFIGURE_MAXIMUM_SEMAPHORES 1
#define CONFIGURE_RTEMS_INIT_TASKS_TABLE
#define CONFIGURE_INIT
#include <rtems/confdefs.h>
