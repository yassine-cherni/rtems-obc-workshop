# Lab 04: Fault detection, watchdog recovery and safe mode

This lab extends the packet OBC from Lab 03 with a hardware watchdog and a small fault-detection, isolation and recovery (FDIR) path. A health worker reports progress. A supervisor refreshes the STM32F407 independent watchdog only while that progress continues. A telecommand can deliberately stop the worker, causing a watchdog reset. The next boot reports the reset and enters a latched safe mode.

> **Hardware warning:** this lab intentionally resets the board. Run it only on the workshop bench, with no actuators or external equipment connected. The watchdog registers and timeout are STM32F407-specific teaching code, not flight-qualified FDIR software. The timeout depends on the internal low-speed oscillator tolerance.

## 1. Build and flash

Start the development container from the repository root:

```bash
./run.sh
```

Inside the container:

```bash
cd /work/labs/04-lab
rtems-build
arm-rtems7-objcopy -O binary \
  build/arm-rtems7-stm32f4/fdir_obc.exe \
  build/arm-rtems7-stm32f4/fdir_obc.bin
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg \
  -c "program build/arm-rtems7-stm32f4/fdir_obc.bin 0x08000000 verify reset exit"
```

The target emits the same binary packet stream as Lab 03. Do not open it with picocom.

## 2. Connect the ground console

On the host, install the Lab 03 console dependencies and use the same packet decoder:

```bash
python3 -m venv .venv-lab04
. .venv-lab04/bin/activate
python -m pip install -r labs/03-lab/tools/requirements.txt
python labs/03-lab/tools/obc_console.py \
  --port /dev/serial/by-id/usb-Raspberry_Pi_Debugprobe*-if01 \
  --ping --seconds 10
```

Close any other program using the serial port.

## 3. Observe normal housekeeping

The OBC sends one housekeeping packet per second. The fixed 24-byte payload includes uptime, received packet count, CRC errors, command count, LED mask, safe-mode flag, boot count, watchdog reset count and fault count.

At startup, the OBC sends an event packet containing the reset flags and current recovery state.

## 4. Inject a supervised-worker fault

The Lab 03 host console includes the Lab 04 telecommands. On the host, run:

```bash
python labs/03-lab/tools/obc_console.py \
  --port /dev/serial/by-id/usb-Raspberry_Pi_Debugprobe*-if01 \
  --inject-fault --seconds 8
```

This sends a TC on APID `0x180`, service/subservice `1/4`, with payload `A5`. The OBC acknowledges the command, stops advancing the health-worker heartbeat, and the supervisor stops refreshing the IWDG. The board should reset after approximately two seconds (the exact timeout is oscillator-dependent).

## 5. Verify recovery

After the reset, the OBC should:

- increment its retained boot counter;
- identify the IWDG reset flag and increment the watchdog-reset counter;
- latch safe mode in the retained `.noinit` state;
- illuminate the blue LED to indicate safe mode;
- resume housekeeping telemetry.

The counters are held in RAM across a watchdog reset, not across complete power removal. A power cycle may clear them.

## 6. Clear safe mode

After confirming that housekeeping is flowing again, clear safe mode:

```bash
python labs/03-lab/tools/obc_console.py \
  --port /dev/serial/by-id/usb-Raspberry_Pi_Debugprobe*-if01 \
  --clear-safe --seconds 5
```

This sends APID `0x180`, service/subservice `1/5`, payload `A5`. The OBC clears the safe-mode latch and returns the LED indication to green. The watchdog supervisor continues to require a changing heartbeat before feeding the watchdog.

## 7. Expected demonstration

1. Normal telemetry shows `safe_mode=0` and a stable watchdog-reset count.
2. Send the fault-injection command.
3. Observe the telemetry stream pause while the board resets.
4. Telemetry returns with an increased boot count and watchdog-reset count.
5. Safe mode is asserted until explicitly cleared.

## Troubleshooting

| Symptom | Check |
|---|---|
| No telemetry after flashing | Confirm USART2 is enabled, wiring is GP4→PA3, GP5→PA2 and GND→GND, and the host has the correct serial port |
| No reset after fault injection | Confirm the command ACK is successful, service/subservice are `1/4`, payload is `A5`, and the health worker is not still progressing |
| Safe mode does not persist | Confirm the linker script retains `.noinit` during a watchdog reset; this state is not non-volatile storage |
| Board repeatedly resets | Reflash the known-good Lab 03 image using ST-LINK; disconnect external circuitry and check power |
| Reset counter returns to zero after power cycle | Expected: `.noinit` is RAM retention, not flash or EEPROM |
