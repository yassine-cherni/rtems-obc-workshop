/*
 * Lab 01: every press of the USER button lights one more LED.
 *
 *   press 1 -> 1 LED, press 2 -> 2 LEDs, press 3 -> 3, press 4 -> 4,
 *   press 5 -> back to 0 LEDs, and so on.
 *
 * Init configures the board and starts one task that samples the button every
 * 10 ms. A press is accepted only after the new level has been read
 * DEBOUNCE_SAMPLES times in a row, which filters contact bounce.
 */
#include <rtems.h>

#include "board.h"

#define POLL_PERIOD_MS   10
#define DEBOUNCE_SAMPLES 3
#define BUTTON_PRIORITY  100

static rtems_task button_task(rtems_task_argument arg)
{
  const rtems_interval period = RTEMS_MILLISECONDS_TO_TICKS(POLL_PERIOD_MS);
  uint32_t lit = 0;
  bool stable = false;
  uint32_t agree = 0;

  (void) arg;

  board_leds_show(lit);

  for (;;) {
    bool raw = board_button_pressed();

    if (raw != stable) {
      if (++agree >= DEBOUNCE_SAMPLES) {
        stable = raw;
        agree = 0;

        if (stable) {
          lit = (lit + 1) % (BOARD_LED_COUNT + 1);
          board_leds_show(lit);
        }
      }
    } else {
      agree = 0;
    }

    (void) rtems_task_wake_after(period);
  }
}

rtems_task Init(rtems_task_argument ignored)
{
  rtems_id id;
  rtems_status_code sc;

  (void) ignored;

  board_init();

  sc = rtems_task_create(
    rtems_build_name('B', 'T', 'N', ' '),
    BUTTON_PRIORITY,
    RTEMS_MINIMUM_STACK_SIZE,
    RTEMS_DEFAULT_MODES,
    RTEMS_DEFAULT_ATTRIBUTES,
    &id
  );
  if (sc != RTEMS_SUCCESSFUL) {
    rtems_fatal(RTEMS_FATAL_SOURCE_APPLICATION, sc);
  }

  sc = rtems_task_start(id, button_task, 0);
  if (sc != RTEMS_SUCCESSFUL) {
    rtems_fatal(RTEMS_FATAL_SOURCE_APPLICATION, sc);
  }

  rtems_task_exit();
}

/*
 * RTEMS application configuration. Read by <rtems/confdefs.h>, which turns
 * these macros into the kernel tables that are linked into the executable.
 */
#define CONFIGURE_APPLICATION_NEEDS_CLOCK_DRIVER

/* 1 ms clock tick, so RTEMS_MILLISECONDS_TO_TICKS(10) is 10 ticks. */
#define CONFIGURE_MICROSECONDS_PER_TICK 1000

/* The button task. Init itself is configured separately. */
#define CONFIGURE_MAXIMUM_TASKS 1

#define CONFIGURE_RTEMS_INIT_TASKS_TABLE
#define CONFIGURE_INIT

#include <rtems/confdefs.h>
