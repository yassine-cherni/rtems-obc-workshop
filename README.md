# rtems-obc-workshop

Hands-on RTEMS 7 workshop on the STM32F407 Discovery: six labs from build chain to mini spacecraft OBC and fault tolerance. A Raspberry Pi Pico 2 running debugprobe provides the USB serial console. Developed on Void Linux.

## Hardware

- STM32F407G-DISC1 (on-board ST-LINK for flashing and debugging)
- Raspberry Pi Pico 2 (USB-UART console on USART2, 115200 8N1)

![Wiring between the STM32F4 Discovery and the Pico 2](docs/images/wiring_stm32f4_RPI-pico2.jpg)

| Pico 2 | STM32F4 Discovery |
|---|---|
| GP4 (pin 6, TX) | PA3 (USART2 RX) |
| GP5 (pin 7, RX) | PA2 (USART2 TX) |
| GND (pin 3) | GND |

## Quick start

```bash
cd firmware/hello-uart
make && make flash
picocom -b 115200 /dev/serial/by-id/usb-Raspberry_Pi_Debugprobe*-if01
```

Press the black reset button. You should see the `STM32F407 ready` banner and an `alive` line every second.

## Docs

- [Pico 2 setup (debugprobe console)](docs/pico2-setup.md)
- [UART echo test](docs/uart-echo-test.md)

## Firmware

- [`firmware/hello-uart`](firmware/hello-uart): bare-metal USART2 test (banner, heartbeat, button counter, echo)

## TODO

### Setup: Pico 2 console

- [x] Download `debugprobe_on_pico2.uf2`
- [x] Flash the Pico 2 on Void Linux (mount method)
- [x] Verify `2e8a:000c` in `lsusb` and the debugprobe port in `/dev/serial/by-id/`
- [x] Loopback test (GP4 to GP5)
- [x] Wire Pico 2 to the STM32F4 Discovery (GP4 to PA3, GP5 to PA2, GND)
- [x] STM32 UART echo test (banner, heartbeat, button messages, typed echo)
- [ ] Optional udev rule for a stable `/dev/rtems-uart` symlink

### Toolchain

- [ ] Install the RTEMS 7 ARM toolchain
- [ ] Build the STM32F4 BSP
- [ ] Hello World builds to a valid ARM ELF
- [ ] Flash and debug through ST-LINK with OpenOCD

### Labs

- [ ] Lab 01: Build chain
- [ ] Lab 02: First boot
- [ ] Lab 03: Scheduling and jitter
- [ ] Lab 04: Priority inversion
- [ ] Lab 05: Mini OBC
- [ ] Lab 06: Fault tolerance

### Documentation

- [ ] Installation guide
- [ ] Troubleshooting
- [ ] Instructor guide
