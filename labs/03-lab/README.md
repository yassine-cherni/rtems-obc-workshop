# Lab 03: CCSDS packets and the OBC command/telemetry link

This lab turns the STM32F407 into a small packet-oriented onboard computer. It sends housekeeping telemetry and accepts telecommands over the Pico 2 USB-UART bridge.

The implementation uses the CCSDS Space Packet primary header. A small workshop-specific UART envelope adds stream synchronization, a packet length and CRC-16 so the receiver can find packet boundaries and reject corrupted frames. The UART envelope is **not** a CCSDS transfer frame.

## 1. Build and flash

Start the workshop container from the repository root:

```bash
./run.sh
```

Then, inside the container:

```bash
cd /work/labs/03-lab
rtems-build
arm-rtems7-objcopy -O binary \
  build/arm-rtems7-stm32f4/mini_obc.exe \
  build/arm-rtems7-stm32f4/mini_obc.bin
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg \
  -c "program build/arm-rtems7-stm32f4/mini_obc.bin 0x08000000 verify reset exit"
```

The target sends binary frames. Do not use picocom to interpret this stream; it will look like terminal garbage. Use the host decoder below.

## 2. Install the host tool

On the host, from the repository root:

```bash
python3 -m venv .venv-lab03
. .venv-lab03/bin/activate
python -m pip install -r labs/03-lab/tools/requirements.txt
```

## 3. Find the Pico 2 serial device

```bash
ls -l /dev/serial/by-id/
```

Use the `usb-Raspberry_Pi_Debugprobe...-if01` port. Close picocom and any other program using this serial port before starting the host tool.

## 4. Receive housekeeping and send a ping

```bash
python labs/03-lab/tools/obc_console.py \
  --port /dev/serial/by-id/usb-Raspberry_Pi_Debugprobe*-if01 \
  --ping --seconds 10
```

The tool prints decoded APID, sequence count, onboard timestamp, service/subservice and housekeeping fields.

## 5. Set the LEDs using a telecommand

```bash
python labs/03-lab/tools/obc_console.py \
  --port /dev/serial/by-id/usb-Raspberry_Pi_Debugprobe*-if01 \
  --led-mask 0x5 --seconds 5
```

Mask bit 0 controls green, bit 1 orange, bit 2 red and bit 3 blue. `0x5` lights green and red.

## 6. Run host protocol tests

```bash
python -m unittest discover -s labs/03-lab/tests -v
```

These tests exercise packet encoding/decoding, incremental UART-frame decoding and CRC rejection. They do not replace a hardware-in-the-loop test.

## 7. Expected APIDs

| APID | Direction | Purpose |
|---:|---|---|
| `0x080` | OBC → host | Housekeeping telemetry |
| `0x081` | OBC → host | Event reports |
| `0x180` | Host → OBC | Telecommands |
| `0x181` | OBC → host | Command acknowledgements |

## Troubleshooting

| Symptom | Check |
|---|---|
| Decoder receives no frames | Confirm firmware is flashed, USART2 wiring is correct, baud is 115200 and the correct Debug Probe interface is selected |
| Decoder reports CRC errors | Check UART wiring, common GND, baud rate and electrical noise; CRC errors mean a complete candidate frame failed its check |
| OBC ACK status is 2 | The service/subservice or payload is not supported by this lab build |
| Port is busy | Close picocom and all other readers/writers before launching the Python tool |
| UART shows unreadable symbols | This is a binary packet stream; use `obc_console.py`, not a text terminal |
