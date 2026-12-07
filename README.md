# RTEMS OBC Workshop

Hands-on RTEMS 7 workshop on the STM32F407 Discovery. Six progressive labs covering the RTEMS build chain, real-time scheduling, fault tolerance, and the development of a mini spacecraft On-Board Computer (OBC).

The workshop uses a Raspberry Pi Pico 2 running Debug Probe firmware as a USB serial console and an STM32F407 Discovery as the target platform.

Developed on Void Linux.

## Hardware

| Component | Purpose |
|---|---|
| STM32F407G-DISC1 | Target board with on-board ST-LINK for flashing and debugging |
| Raspberry Pi Pico 2 | USB-UART console using Debug Probe firmware |
| USB connections | ST-LINK programming/debugging and serial communication |

### UART wiring

The Pico 2 provides the USB serial interface to the STM32F4 Discovery through USART2.

![Wiring between the STM32F4 Discovery and the Pico 2](docs/images/wiring_stm32f4_RPI-pico2.jpg)

| Pico 2 | STM32F4 Discovery |
|---|---|
| GP4 (pin 6, TX) | PA3 (USART2 RX) |
| GP5 (pin 7, RX) | PA2 (USART2 TX) |
| GND (pin 3) | GND |

## Quick start

The workshop provides a persistent Docker development environment containing the RTEMS 7 ARM toolchain, STM32F4 BSP, Waf build system, OpenOCD, ST-LINK utilities, and Picocom.

### 1. Clone the repository

```bash
git clone https://github.com/yassine-cherni/rtems-obc-workshop.git
cd rtems-obc-workshop
```

### 2. Start the development environment

```bash
chmod +x run.sh
./run.sh
```

The launcher pulls the latest published image when necessary, creates or reuses the persistent container, and opens an interactive shell.

The repository is mounted at `/work` inside the container. Changes to source files and build outputs are immediately reflected on the host.

### 3. Hardware access

On supported native Linux Docker hosts, the launcher exposes the host device tree to the container for USB and serial access.

Check the Raspberry Pi Debug Probe:

```bash
ls -l /dev/serial/by-id/
```

Open the UART console:

```bash
picocom -b 115200 \
  /dev/serial/by-id/usb-Raspberry_Pi_Debugprobe*-if01
```

Check ST-LINK:

```bash
st-info --probe
```

The container includes OpenOCD and ST-LINK utilities for programming and debugging.

**Note:** The development container uses privileged USB access. Run it only with the trusted workshop image.

### 4. Persistent container commands

The development container is preserved when you exit its interactive shell.

| Command | Description |
|---|---|
| `./run.sh` | Pull and enter the development environment |
| `./run.sh --no-pull` | Use the locally cached image |
| `./run.sh --status` | Inspect the container |
| `./run.sh --stop` | Stop the persistent container |
| `./run.sh --recreate` | Back up and recreate the container with the current image |

See [docker/README.md](docker/README.md) for the complete environment and hardware instructions.

## Development environment

The container provides:

- RTEMS 7 ARM cross-compilation toolchain (`arm-rtems7-*`)
- RTEMS 7 kernel and `arm/stm32f4` BSP
- RTEMS Waf build system
- `rtems-build` helper
- OpenOCD
- ST-LINK utilities
- Picocom

The published image currently targets `linux/amd64`.

**Current firmware distinction:** `firmware/hello-uart` is a bare-metal application that uses `arm-none-eabi-gcc`. This compiler is not currently included in the RTEMS container. The existing bare-metal application must be built using its corresponding host toolchain until that toolchain is added to the image or the application is migrated to RTEMS.

## Documentation

- [Pico 2 setup (Debug Probe console)](docs/pico2-setup.md)
- [UART echo test](docs/uart-echo-test.md)
- [Docker development environment](docker/README.md)

## Firmware

- [`firmware/hello-uart`](firmware/hello-uart): bare-metal USART2 test featuring a startup banner, heartbeat, button counter, and UART echo.

## Workshop labs

| Lab | Topic | Description |
|---|---|---|
| 01 | Build chain | RTEMS toolchain, BSP configuration, compilation and linking |
| 02 | First boot | Building and running the first RTEMS application |
| 03 | Scheduling and jitter | Tasks, priorities, timing and deterministic execution |
| 04 | Priority inversion | Task synchronization and real-time scheduling issues |
| 05 | Mini OBC | Building a small spacecraft onboard computer architecture |
| 06 | Fault tolerance | Error detection, recovery and fault management |

## Project status

### Hardware and console setup

- [x] Download Debug Probe firmware for Pico 2
- [x] Flash Pico 2 on Void Linux
- [x] Verify USB identification (`2e8a:000c`)
- [x] Verify Debug Probe serial device under `/dev/serial/by-id/`
- [x] Perform UART loopback test (GP4 to GP5)
- [x] Wire Pico 2 to STM32F4 Discovery
- [x] Verify STM32 UART communication (banner, heartbeat, button messages and echo)
- [ ] Optional udev rule for a stable `/dev/rtems-uart` symlink

### RTEMS development environment

- [x] Create RTEMS 7 ARM Dockerfile
- [x] Configure STM32F4 BSP build
- [x] Add RTEMS Waf integration
- [x] Add persistent development container launcher
- [x] Configure repository bind mount
- [x] Configure USB and serial device access
- [ ] Build and validate Docker image
- [ ] Publish image to GitHub Container Registry
- [ ] Verify CI smoke test
- [ ] Verify STM32F4 application compilation
- [ ] Verify ST-LINK flashing and debugging from container
- [ ] Verify Pico 2 UART console from container

### Workshop labs

- [ ] Lab 01: Build chain
- [ ] Lab 02: First boot
- [ ] Lab 03: Scheduling and jitter
- [ ] Lab 04: Priority inversion
- [ ] Lab 05: Mini OBC
- [ ] Lab 06: Fault tolerance

### Documentation

- [ ] Installation guide
- [ ] Troubleshooting guide
- [ ] Instructor guide
- [ ] Lab instructions and exercises
