# Lab 02: Scheduling, priority inversion and periodic execution

This lab adds real-time scheduling behaviour to the workshop OBC. It demonstrates priority inversion, the RTEMS priority-inheritance protocol, and periodic tasks managed by the RTEMS Rate Monotonic Manager.

The RTEMS application uses the STM32F407 Discovery and the Pico 2 USART2 console. No additional wiring is required.

## 1. Start the development environment

On the host, from the repository root:

```bash
./run.sh
```

## 2. Open the serial console

Inside the container:

```bash
picocom -b 115200 /dev/serial/by-id/usb-Raspberry_Pi_Debugprobe*-if01
```

Leave this terminal open. If you prefer, open the port from the host instead, but do not open the same serial device twice.

## 3. Build

In another shell inside the container:

```bash
cd /work/labs/02-lab
rtems-build
```

The ELF is:

```text
build/arm-rtems7-stm32f4/scheduling_demo.exe
```

## 4. Flash

```bash
arm-rtems7-objcopy -O binary \
  build/arm-rtems7-stm32f4/scheduling_demo.exe \
  build/arm-rtems7-stm32f4/scheduling_demo.bin
```

```bash
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg \
  -c "program build/arm-rtems7-stm32f4/scheduling_demo.bin 0x08000000 verify reset exit"
```

## 5. Observe the priority-inversion experiment

The application first runs three tasks:

| Task | RTEMS priority | Role |
|---|---:|---|
| High | 1 | Waits for the shared mutex |
| Medium | 2 | CPU-bound work that does not need the mutex |
| Low | 3 | Owns the mutex initially |

The low task holds the mutex while sleeping. The high task then attempts to obtain it and blocks. The medium task becomes ready.

By default, the experiment uses a mutex without priority inheritance. The medium task runs before the low task can release the mutex. The high task is therefore indirectly delayed by a task that does not use the resource.

The serial console prints the observed event order after the experiment finishes.

## 6. Repeat with priority inheritance

Open `src/init.c` and change:

```c
#define LAB02_USE_INHERITANCE 0
```

to:

```c
#define LAB02_USE_INHERITANCE 1
```

Rebuild and flash again. The low-priority mutex owner should inherit the high task's priority while the high task is blocked. When the low task wakes, it runs ahead of the medium task, releases the mutex, and allows the high task to proceed.

Compare the two event traces. Do not compare absolute times from the UART output: the experiment intentionally prints only after the scheduling sequence to avoid distorting it.

## 7. Observe rate-monotonic periods

After the mutex experiment, two periodic tasks run:

| Task | Period | Initial priority |
|---|---:|---:|
| Fast | 20 ms | 4 |
| Slow | 50 ms | 5 |

Each task uses `rtems_rate_monotonic_create()` and `rtems_rate_monotonic_period()`. Once both tasks finish their sample windows, the application prints the RTEMS period count and missed-period count.

The workload loop counts are teaching parameters, not calibrated execution times. Change `RM_FAST_WORK`, `RM_SLOW_WORK`, and the periods to explore overload and missed deadlines. Keep UART output outside the timed loops.

## 8. RTEMS scheduler options to explore

RTEMS supports selectable uniprocessor scheduler implementations. The default deterministic-priority scheduler uses per-priority ready queues and a bitmap to make dispatch selection predictable. The simple-priority scheduler provides priority scheduling with a simpler data structure and lower scheduler memory overhead. RTEMS also provides EDF (earliest-deadline-first) and CBS (constant-bandwidth-server) scheduler options. These are selected/configured as part of the RTEMS application/BSP build; they are not switches that can safely be changed at runtime in this demo.

This lab uses the Rate Monotonic Manager with the default fixed-priority scheduler. Treat EDF/CBS as an instructor-led extension: compare the same periodic workload under a different scheduler build and preserve the same measurement method. Do not claim these algorithms are unique to RTEMS; other operating systems and RTOSes also provide deadline-oriented scheduling. RTEMS is interesting because it exposes several scheduler implementations in the same real-time executive, including CBS resource-budget scheduling.

## 9. Expected result

The exact period statistics depend on the compiler, clock configuration and workload constants. The important check is the event ordering:

- Without inheritance: `MEDIUM_END` should appear before `LOW_UNLOCKED` and `HIGH_ACQUIRED_LOCK`.
- With inheritance: `LOW_UNLOCKED` and `HIGH_ACQUIRED_LOCK` should appear before `MEDIUM_END`.

The Rate Monotonic Manager should report non-zero period counts. Missed periods may be zero with the default workload; increase the workload deliberately to study overload.

## Troubleshooting

| Symptom | Check |
|---|---|
| No UART output | Confirm USART2 is enabled in `bspopts.h`, Pico wiring is GP4→PA3, GP5→PA2 and GND→GND, and no other program owns the serial port |
| Task creation fails | Check `CONFIGURE_MAXIMUM_TASKS` and `CONFIGURE_MAXIMUM_SEMAPHORES` at the bottom of `src/init.c` |
| Both runs show the same order | Confirm `LAB02_USE_INHERITANCE` was changed, rebuild completed, and the new `.bin` was flashed |
| Period counters stay zero | Confirm the clock driver is configured and the application has a 1 ms tick |
