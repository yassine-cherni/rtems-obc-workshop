# Lab 04 student recap: FDIR and watchdog recovery

## What was added

The mini OBC now has a health worker, a watchdog supervisor, a hardware independent watchdog (IWDG), reset-cause inspection, retained counters and a safe-mode latch.

## The supervision rule

The health worker periodically increments a heartbeat. The supervisor samples it. The watchdog is refreshed only when the heartbeat has changed since the previous sample. If the worker stops progressing, the supervisor stops feeding the watchdog and the STM32 resets.

This is stronger than feeding the watchdog unconditionally from a timer: a periodic interrupt could continue running while an application task is deadlocked. In this teaching design, the supervisor checks evidence of worker progress.

## Recovery state

The target checks the STM32 reset flags during startup. When the IWDG reset flag is present, it increments the watchdog-reset counter and sets a safe-mode latch. The demonstration stores this state in `.noinit` RAM, so it can survive a watchdog reset but is not guaranteed to survive power removal.

Safe mode is intentionally simple: a blue LED indication, a telemetry flag, and rejection of normal LED-control commands until an explicit clear command is accepted.

## Workshop command profile

| Service | Subservice | Payload | Meaning |
|---:|---:|---|---|
| 1 | 2 | empty | Ping |
| 1 | 4 | `A5` | Stop health-worker progress; demonstrate watchdog recovery (`--inject-fault`) |
| 1 | 5 | `A5` | Clear safe-mode latch (`--clear-safe`) |
| 1 | 1 | one byte | Set LED mask; rejected in safe mode |

All telecommands use APID `0x180`. Acknowledgements use APID `0x181`.

## Safety and limitations

- The direct register addresses are for the STM32F407 family used in this workshop.
- The nominal two-second watchdog period depends on the LSI oscillator and is not a precision timebase.
- `.noinit` retention is volatile RAM retention, not persistent storage.
- This is an instructional FDIR example, not a flight-qualified watchdog, fault containment or recovery architecture.
- Fault injection deliberately resets the MCU. Perform it only on an isolated development board.
