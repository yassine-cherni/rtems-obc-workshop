/*
 * Lab 02: scheduling behaviour on the single-core STM32F407.
 *
 * Build once with LAB02_USE_INHERITANCE=0, then change it to 1 and rebuild.
 * The first experiment makes medium priority delay a low-priority lock owner
 * while a high-priority task waits.  With inheritance, the low task inherits
 * the waiter's priority and runs as soon as its timed sleep ends.
 *
 * The second experiment uses the RTEMS Rate Monotonic Manager for two periodic
 * tasks.  Work is deliberately bounded and no UART output occurs in the loops.
 */
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <rtems.h>

#define LAB02_USE_INHERITANCE 0

#define PRIORITY_HIGH   1
#define PRIORITY_MEDIUM 2
#define PRIORITY_LOW    3

#define PI_LOW_HOLD_TICKS  10u
#define PI_MEDIUM_RUN_TICKS 50u

#define RM_FAST_PERIOD_TICKS 20u
#define RM_SLOW_PERIOD_TICKS 50u
#define RM_JOBS 40u
#define RM_FAST_WORK 80000u
#define RM_SLOW_WORK 150000u

#define EVENT_CAPACITY 16u

enum {
  EV_LOW_LOCKED = 1,
  EV_HIGH_WAITING,
  EV_MEDIUM_START,
  EV_LOW_UNLOCKED,
  EV_HIGH_ACQUIRED,
  EV_MEDIUM_END
};

static rtems_id mutex_id;
static rtems_id gate_low_id;
static rtems_id gate_low_locked_id;
static rtems_id gate_high_id;
static rtems_id gate_medium_id;
static rtems_id done_low_id;
static rtems_id done_high_id;
static rtems_id done_medium_id;

static volatile uint8_t events[EVENT_CAPACITY];
static volatile uint32_t event_count;
static volatile uint32_t work_sink;

static volatile bool rm_fast_done;
static volatile bool rm_slow_done;
static rtems_id rm_fast_id;
static rtems_id rm_slow_id;

static void require_success(rtems_status_code sc)
{
  if (sc != RTEMS_SUCCESSFUL) {
    rtems_fatal(RTEMS_FATAL_SOURCE_APPLICATION, sc);
  }
}

static void record_event(uint8_t event)
{
  uint32_t index = event_count;
  if (index < EVENT_CAPACITY) {
    events[index] = event;
    event_count = index + 1u;
  }
}

static void wait_forever(rtems_id semaphore)
{
  require_success(rtems_semaphore_obtain(semaphore, RTEMS_WAIT, RTEMS_NO_TIMEOUT));
}

static void release_semaphore(rtems_id semaphore)
{
  require_success(rtems_semaphore_release(semaphore));
}

static void low_task(rtems_task_argument arg)
{
  (void) arg;
  wait_forever(gate_low_id);
  wait_forever(mutex_id);
  record_event(EV_LOW_LOCKED);
  release_semaphore(gate_low_locked_id);

  /* Hold the mutex while asleep.  The medium task becomes runnable meanwhile. */
  require_success(rtems_task_wake_after(PI_LOW_HOLD_TICKS));
  release_semaphore(mutex_id);
  record_event(EV_LOW_UNLOCKED);
  release_semaphore(done_low_id);
  rtems_task_exit();
}

static void high_task(rtems_task_argument arg)
{
  (void) arg;
  wait_forever(gate_high_id);
  record_event(EV_HIGH_WAITING);
  wait_forever(mutex_id);
  record_event(EV_HIGH_ACQUIRED);
  release_semaphore(mutex_id);
  release_semaphore(done_high_id);
  rtems_task_exit();
}

static void medium_task(rtems_task_argument arg)
{
  rtems_interval start;
  (void) arg;

  wait_forever(gate_medium_id);
  record_event(EV_MEDIUM_START);
  start = rtems_clock_get_ticks_since_boot();
  while ((rtems_interval) (rtems_clock_get_ticks_since_boot() - start) <
         PI_MEDIUM_RUN_TICKS) {
    /* Intentional CPU-bound work: do not print from the timed experiment. */
    work_sink++;
  }
  record_event(EV_MEDIUM_END);
  release_semaphore(done_medium_id);
  rtems_task_exit();
}

static void create_semaphore(rtems_name name, uint32_t count,
                             rtems_attribute attributes, rtems_id *id)
{
  require_success(rtems_semaphore_create(name, count, attributes, 0, id));
}

static void create_task(rtems_name name, rtems_task_priority priority,
                        rtems_task_entry entry, rtems_id *id)
{
  require_success(rtems_task_create(name, priority, RTEMS_MINIMUM_STACK_SIZE,
                                    RTEMS_DEFAULT_MODES,
                                    RTEMS_DEFAULT_ATTRIBUTES, id));
  require_success(rtems_task_start(*id, entry, 0));
}

static const char *event_name(uint8_t event)
{
  switch (event) {
    case EV_LOW_LOCKED: return "LOW_LOCKED";
    case EV_HIGH_WAITING: return "HIGH_WAITING_FOR_LOCK";
    case EV_MEDIUM_START: return "MEDIUM_START";
    case EV_LOW_UNLOCKED: return "LOW_UNLOCKED";
    case EV_HIGH_ACQUIRED: return "HIGH_ACQUIRED_LOCK";
    case EV_MEDIUM_END: return "MEDIUM_END";
    default: return "UNKNOWN";
  }
}

static void run_priority_inversion(void)
{
  rtems_attribute mutex_attributes =
    RTEMS_BINARY_SEMAPHORE | RTEMS_PRIORITY;

#if LAB02_USE_INHERITANCE
  mutex_attributes = RTEMS_BINARY_SEMAPHORE | RTEMS_PRIORITY |
                     RTEMS_INHERIT_PRIORITY;
#endif

  event_count = 0;
  create_semaphore(rtems_build_name('L','O','C','K'), 1,
                   mutex_attributes, &mutex_id);
  create_semaphore(rtems_build_name('G','L','O','W'), 0,
                   RTEMS_SIMPLE_BINARY_SEMAPHORE | RTEMS_FIFO, &gate_low_id);
  create_semaphore(rtems_build_name('L','O','K','D'), 0,
                   RTEMS_SIMPLE_BINARY_SEMAPHORE | RTEMS_FIFO, &gate_low_locked_id);
  create_semaphore(rtems_build_name('G','H','I','G'), 0,
                   RTEMS_SIMPLE_BINARY_SEMAPHORE | RTEMS_FIFO, &gate_high_id);
  create_semaphore(rtems_build_name('G','M','E','D'), 0,
                   RTEMS_SIMPLE_BINARY_SEMAPHORE | RTEMS_FIFO, &gate_medium_id);
  create_semaphore(rtems_build_name('D','L','O','W'), 0,
                   RTEMS_SIMPLE_BINARY_SEMAPHORE | RTEMS_FIFO, &done_low_id);
  create_semaphore(rtems_build_name('D','H','I','G'), 0,
                   RTEMS_SIMPLE_BINARY_SEMAPHORE | RTEMS_FIFO, &done_high_id);
  create_semaphore(rtems_build_name('D','M','E','D'), 0,
                   RTEMS_SIMPLE_BINARY_SEMAPHORE | RTEMS_FIFO, &done_medium_id);

  {
    rtems_id id;
    create_task(rtems_build_name('L','O','W',' '), PRIORITY_LOW, low_task, &id);
    create_task(rtems_build_name('M','E','D',' '), PRIORITY_MEDIUM, medium_task, &id);
    create_task(rtems_build_name('H','I','G','H'), PRIORITY_HIGH, high_task, &id);
  }

  release_semaphore(gate_low_id);
  wait_forever(gate_low_locked_id);
  release_semaphore(gate_high_id);
  /* High blocks on the mutex; Init then releases the medium-priority task. */
  release_semaphore(gate_medium_id);

  wait_forever(done_low_id);
  wait_forever(done_high_id);
  wait_forever(done_medium_id);

  printf("\nPriority inversion experiment: %s\n",
#if LAB02_USE_INHERITANCE
         "PRIORITY INHERITANCE ENABLED"
#else
         "NO PRIORITY INHERITANCE"
#endif
  );
  for (uint32_t i = 0; i < event_count; ++i) {
    printf("  %02" PRIu32 "  %s\n", i + 1u, event_name(events[i]));
  }
#if LAB02_USE_INHERITANCE
  printf("Expected: LOW_UNLOCKED and HIGH_ACQUIRED occur before MEDIUM_END.\n");
#else
  printf("Expected: MEDIUM_END occurs before LOW_UNLOCKED and HIGH_ACQUIRED.\n");
#endif
}

static void periodic_task(rtems_task_argument arg)
{
  bool is_fast = (arg == 1u);
  rtems_interval period = is_fast ? RM_FAST_PERIOD_TICKS : RM_SLOW_PERIOD_TICKS;
  uint32_t work = is_fast ? RM_FAST_WORK : RM_SLOW_WORK;
  rtems_id period_id;
  rtems_status_code sc;
  volatile uint32_t local = 0;

  require_success(rtems_rate_monotonic_create(
    is_fast ? rtems_build_name('R','M','F','T') : rtems_build_name('R','M','S','L'),
    &period_id
  ));
  if (is_fast) {
    rm_fast_id = period_id;
  } else {
    rm_slow_id = period_id;
  }

  /* First call starts the period. Later calls wait for the next release. */
  require_success(rtems_rate_monotonic_period(period_id, period));
  for (uint32_t job = 0; job < RM_JOBS; ++job) {
    for (uint32_t i = 0; i < work; ++i) {
      local = (local << 1) ^ (i + 0x9E3779B9u);
    }
    work_sink ^= local;
    sc = rtems_rate_monotonic_period(period_id, period);
    if (sc != RTEMS_SUCCESSFUL && sc != RTEMS_TIMEOUT) {
      rtems_fatal(RTEMS_FATAL_SOURCE_APPLICATION, sc);
    }
  }

  if (is_fast) {
    rm_fast_done = true;
  } else {
    rm_slow_done = true;
  }
  require_success(rtems_task_suspend(RTEMS_SELF));
  rtems_task_exit();
}

static void run_rate_monotonic_demo(void)
{
  rtems_id fast_task_id;
  rtems_id slow_task_id;
  rtems_rate_monotonic_period_statistics fast_stats;
  rtems_rate_monotonic_period_statistics slow_stats;

  rm_fast_done = false;
  rm_slow_done = false;
  create_task(rtems_build_name('R','M','F','T'), 4, periodic_task, &fast_task_id);
  create_task(rtems_build_name('R','M','S','L'), 5, periodic_task, &slow_task_id);
  /* The Init task is lower priority than both periodic workers. */
  while (!rm_fast_done || !rm_slow_done) {
    require_success(rtems_task_wake_after(1));
  }

  require_success(rtems_rate_monotonic_get_statistics(rm_fast_id, &fast_stats));
  require_success(rtems_rate_monotonic_get_statistics(rm_slow_id, &slow_stats));
  printf("\nRate-monotonic period statistics\n");
  printf("  fast: period=%" PRIu32 " ms, jobs=%" PRIu32
         ", missed=%" PRIu32 "\n",
         RM_FAST_PERIOD_TICKS, fast_stats.count, fast_stats.missed_count);
  printf("  slow: period=%" PRIu32 " ms, jobs=%" PRIu32
         ", missed=%" PRIu32 "\n",
         RM_SLOW_PERIOD_TICKS, slow_stats.count, slow_stats.missed_count);
  printf("  RTEMS records period execution and missed-deadline statistics.\n");
  (void) rtems_task_delete(fast_task_id);
  (void) rtems_task_delete(slow_task_id);
}

rtems_task Init(rtems_task_argument ignored)
{
  (void) ignored;
  printf("\nRTEMS OBC WORKSHOP - LAB 02\n");
  printf("UART console: USART2, 115200 8N1\n");
  printf("Clock tick: 1 ms\n");
  run_priority_inversion();
  run_rate_monotonic_demo();
  printf("\nLab 02 complete. Change LAB02_USE_INHERITANCE to 1 and repeat.\n");
  rtems_task_exit();
}

#define CONFIGURE_APPLICATION_NEEDS_CLOCK_DRIVER
#define CONFIGURE_APPLICATION_NEEDS_CONSOLE_DRIVER
#define CONFIGURE_MICROSECONDS_PER_TICK 1000
#define CONFIGURE_INIT_TASK_PRIORITY 10
#define CONFIGURE_MAXIMUM_TASKS 6
#define CONFIGURE_MAXIMUM_SEMAPHORES 8
#define CONFIGURE_MAXIMUM_PERIODS 2
#define CONFIGURE_RTEMS_INIT_TASKS_TABLE
#define CONFIGURE_INIT
#include <rtems/confdefs.h>
