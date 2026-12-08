# RTEMS OBC Workshop

Hands-on RTEMS 7 workshop on the STM32F407 Discovery. Five progressive labs build one mini spacecraft On-Board Computer (OBC), from the RTEMS build chain through real-time scheduling, CCSDS packet handling, fault recovery, and a Dockerized ground-segment dashboard.

The workshop uses a Raspberry Pi Pico 2 running Debug Probe firmware as a USB serial console and an STM32F407 Discovery as the target platform.

Developed on Void Linux using a reproducible Docker-based RTEMS 7 development environment.

## Workshop architecture

The workshop develops one small OBC incrementally rather than treating each lab as an unrelated example. The STM32F407 runs the flight-side RTEMS application. The Raspberry Pi Pico 2 provides the USB-to-UART bridge used by the host for console access, telecommands, and telemetry. The final lab adds a host-side ground segment running in Docker Compose.

| Segment | Components | Responsibility |
|---|---|---|
| Flight segment | STM32F407 Discovery, RTEMS 7 | Scheduling, packet handling, health supervision, watchdog recovery, and OBC state |
| Debug and serial bridge | Raspberry Pi Pico 2 Debug Probe | USB-UART connection between the host and STM32F407 USART2 |
| Ground segment | Python receiver, InfluxDB, Grafana in Docker Compose | Decode telemetry, store time-series measurements, and display OBC status in a browser |

Labs 01-04 run on or communicate with the STM32F407. Lab 05 runs the ground-segment services on the host using Docker Compose; the browser is opened on the host or another machine on the workshop LAN. No X11 server is required.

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

The Pico 2 Debug Probe acts as the USB-to-UART bridge. The STM32F407 remains the RTEMS target.

## Quick start

The workshop provides a persistent Docker development environment containing the RTEMS 7 ARM toolchain, STM32F4 BSP, Waf build system, OpenOCD, ST-LINK utilities, Picocom, and development utilities.

### 1. Clone the repository

```bash
git clone https://github.com/yassine-cherni/rtems-obc-workshop.git

cd rtems-obc-workshop
```

Make the launcher executable:

```bash
chmod +x run.sh
```

### 2. Start the development environment

```bash
./run.sh
```

The launcher:

1. Pulls the latest published image.
2. Creates or reuses the persistent development container.
3. Sets the container hostname to `ws`.
4. Mounts the repository at `/work`.
5. Exposes host USB and serial devices.
6. Runs the interactive shell using the invoking host user's UID and GID.
7. Forwards the host user's supplementary group IDs.
8. Opens an interactive Bash shell.

The default shell runs as the host user, not root.

The interactive prompt displays the username, hostname and current directory:

```text
ros2@ws:/work$
```

The username depends on the host account.

When navigating:

```bash
cd /opt/rtems/7
```

The prompt updates:

```text
ros2@ws:/opt/rtems/7$
```

A bare `cd` returns to the mounted workshop repository:

```bash
cd
pwd
```

```text
/work
```

The environment includes `tree` for directory inspection and `clear` for terminal clearing.

### 3. Optional root access

Root is not required for normal workshop development, compilation, flashing, debugging or UART communication.

For administrative operations, such as installing additional Void Linux packages, open a root shell from the host:

```bash
docker exec -u 0:0 -it \
  -w /work \
  rtems-obc-workshop \
  bash -i
```

The prompt becomes:

```text
root@ws:/work#
```

Install additional packages using XBPS:

```bash
xbps-install -Sy package-name
```

There is no need for `sudo` when already running as root.

Exit with:

```bash
exit
```

For permanent package additions, update `docker/Dockerfile` and rebuild the image rather than relying on interactive installations.

### 4. Hardware access

On supported native Linux Docker hosts, the launcher retains privileged mode and exposes the host device tree to the container:

```bash
--privileged
--mount "type=bind,source=/dev,target=/dev"
```

This provides access to the ST-LINK and Raspberry Pi Debug Probe without requiring the interactive shell to run as root.

Check the Raspberry Pi Debug Probe:

```bash
ls -l /dev/serial/by-id/
```

Open the UART console:

```bash
picocom -b 115200 \
  /dev/serial/by-id/usb-Raspberry_Pi_Debugprobe*-if01
```

Exit Picocom using `Ctrl-A`, followed by `Ctrl-X`.

Check ST-LINK:

```bash
st-info --probe
```

The container includes OpenOCD and ST-LINK utilities for programming and debugging.

**Hardware permissions:** The launcher forwards the host user's supplementary numeric group IDs. If the serial devices are owned by `dialout`, ensure the host user belongs to that group.

Inspect permissions on the host:

```bash
id -nG
getent group dialout
ls -l /dev/ttyACM*
```

If necessary, a host administrator can add the participant to the device-owning group:

```bash
usermod -aG dialout USERNAME
```

Replace `USERNAME` with the actual host username. Log out and back in after changing group membership, then recreate the container:

```bash
./run.sh --recreate
```

See [docs/container-access.md](docs/container-access.md) for additional details.

**Note:** The development container intentionally retains privileged USB access for this trusted local workshop. It assumes a rootful Docker daemon. Rootless Docker and Docker Desktop may require a different hardware-passthrough configuration.

## Persistent container commands

The development container is preserved when you exit its interactive shell.

| Command | Description |
|---|---|
| `./run.sh` | Pull and enter the development environment |
| `./run.sh --no-pull` | Use the locally cached image |
| `./run.sh --status` | Inspect the container |
| `./run.sh --stop` | Stop the persistent container |
| `./run.sh --recreate` | Back up and recreate the container with the current image |
| `./run.sh --help` | Show launcher options |

The container is named:

```text
rtems-obc-workshop
```

Before recreation, the launcher backs up the old container's writable filesystem:

```text
rtems-obc-workshop:backup-<timestamp>
```

The `/work` bind mount is stored directly on the host and is not included in that backup.

**Important:** If you delete and clone the repository again at the same filesystem path, use:

```bash
./run.sh --recreate
```

This ensures that the persistent container uses the new repository mount.

## Development environment

The published Docker image provides:

- Void Linux with glibc.
- RTEMS 7 ARM cross-compilation toolchain (`arm-rtems7-*`).
- RTEMS 7 kernel and `arm/stm32f4` BSP with USART2 (PA2/PA3, 115200 baud) enabled as the console.
- RTEMS Source Builder (RSB) build environment.
- RTEMS Waf build system and RTEMS Waf integration.
- `rtems-build` helper.
- OpenOCD.
- ST-LINK utilities.
- Picocom.
- Bash, Git, Make, Ninja, Python 3 and Vim.
- `tree` and `clear`.

The published image targets `linux/amd64`.

The RTEMS installation is available at:

```text
/opt/rtems/7
```

The STM32F4 BSP is installed at:

```text
/opt/rtems/7/arm-rtems7/stm32f4/
```

The exact upstream source revisions used for the build are recorded in:

```text
/opt/rtems/app-support/BUILDINFO
```

### Building an RTEMS application

Enter a workshop application directory containing a `wscript`:

```bash
cd /work/path/to/rtems-lab
```

Build:

```bash
rtems-build
```

Inspect the generated executable:

```bash
arm-rtems7-size build/arm-rtems7-stm32f4/hello.exe
```

Debug:

```bash
arm-rtems7-gdb build/arm-rtems7-stm32f4/hello.exe
```

### Current firmware distinction

`firmware/hello-uart` is a bare-metal application using `arm-none-eabi-gcc`.

This compiler is not currently included in the RTEMS container. The existing bare-metal application must be built using its corresponding host toolchain until that toolchain is added to the image or the application is migrated to RTEMS.

## Documentation

- [Pico 2 setup (Debug Probe console)](docs/pico2-setup.md)
- [UART echo test](docs/uart-echo-test.md)
- [Docker development environment](docker/README.md)
- [Container access and hardware permissions](docs/container-access.md)
- [Lab 01: RTEMS build chain and GPIO](labs/01-lab/README.md)
- [Lab 02: Scheduling and timing](labs/02-lab/README.md)
- [Lab 03: CCSDS packet handling](labs/03-lab/README.md)
- [Lab 04: Fault tolerance and recovery](labs/04-lab/README.md)
- [Lab 05: Ground segment dashboard](labs/05-lab/README.md)
- [Shared OBC packet profile](labs/common/README.md)

## Firmware

- [`firmware/hello-uart`](firmware/hello-uart): bare-metal USART2 test featuring a startup banner, heartbeat, button counter, and UART echo. This is separate from the RTEMS applications used in Labs 01-04.

## Workshop labs

The five labs progressively extend the same mini OBC. Each lab has a `README.md` with the hands-on procedure and a `STUDENT-recap.md` with the underlying concepts.

| Lab | Topic | Description |
|---|---|---|
| 01 | [RTEMS build chain and GPIO](labs/01-lab/README.md) | Configure and build an RTEMS 7 application for the STM32F407, inspect the ELF, flash the binary, and exercise a button-controlled LED counter. See [STUDENT-recap.md](labs/01-lab/STUDENT-recap.md). |
| 02 | [Real-time scheduling](labs/02-lab/README.md) | Demonstrate priority inversion and priority inheritance, then use the RTEMS Rate Monotonic Manager for periodic tasks and missed-period statistics. See [STUDENT-recap.md](labs/02-lab/STUDENT-recap.md). |
| 03 | [CCSDS packet handling](labs/03-lab/README.md) | Add a packet-oriented command and telemetry link using CCSDS Space Packet primary headers, workshop UART framing and CRC, telecommands, acknowledgements, and housekeeping. See [STUDENT-recap.md](labs/03-lab/STUDENT-recap.md). |
| 04 | [Fault tolerance and recovery](labs/04-lab/README.md) | Add health supervision, the STM32 independent watchdog, reset-cause reporting, fault injection, and a latched safe mode. See [STUDENT-recap.md](labs/04-lab/STUDENT-recap.md). |
| 05 | [Dockerized ground segment](labs/05-lab/README.md) | Run a Python telemetry receiver, InfluxDB, and Grafana in Docker Compose, with replay mode and live serial mode. See [STUDENT-recap.md](labs/05-lab/STUDENT-recap.md). |

Have an idea for a new lab, feature, or improvement? Add it to the workshop wishlist by [opening a GitHub issue](https://github.com/yassine-cherni/rtems-obc-workshop/issues/new).

### Lab dependencies and shared OBC protocol

- Lab 01 establishes the RTEMS build, flash, and GPIO workflow.
- Lab 02 adds task coordination and periodic execution. Its default demonstration uses the RTEMS fixed-priority scheduler and Rate Monotonic Manager. EDF and CBS are discussed as advanced scheduler options, not as unique RTEMS features or as part of the baseline STM32 demo.
- Lab 03 defines the OBC command/telemetry packet stream. Lab 04 reuses this link for fault-injection commands and recovery telemetry.
- Lab 05 consumes the Lab 03/04 telemetry stream. Its replay mode also allows the dashboard to run without a connected board.

The shared packet profile is documented in [labs/common/README.md](labs/common/README.md). It uses a six-byte CCSDS Space Packet primary header and a workshop-specific UART envelope: sync marker, packet length, CCSDS packet, and CRC-16/CCITT-FALSE. The UART envelope is a workshop framing layer, not a CCSDS transfer frame. The workshop secondary header is a compact custom header; this implementation does not claim full ECSS PUS compliance.

### Lab 05 ground-segment quick start

Lab 05 runs on the host, separately from the RTEMS development container. It requires Docker Engine and the Docker Compose v2 plugin. From the repository root:

```bash
cd labs/05-lab
cp .env.example .env
# Edit .env and replace the example credentials before starting the stack.
docker compose up --build -d
docker compose ps
```

Open Grafana on the Docker host at `http://localhost:3000`. To view it from another machine on the same trusted workshop LAN, open `http://HOST_LAN_IP:3000`, replacing `HOST_LAN_IP` with the Docker host's LAN address. The receiver, InfluxDB, and Grafana run in Docker; the browser runs normally on the host or client machine. No X11 server is required.

The default Grafana port binding is intended for a trusted workshop LAN. Restrict it with the host firewall and change all example credentials. Do not forward port 3000 directly to the public Internet. Use a VPN or a properly secured HTTPS reverse proxy for remote access. InfluxDB is not published on a host port. See [Lab 05](labs/05-lab/README.md) for replay mode, live serial mode, and networking details.

## Project status

### Hardware and console setup

- [x] Download Debug Probe firmware for Pico 2
- [x] Flash Pico 2 on Void Linux
- [x] Verify USB identification (`2e8a:000c`)
- [x] Verify Debug Probe serial device under `/dev/serial/by-id/`
- [x] Perform UART loopback test (GP4 to GP5)
- [x] Wire Pico 2 to STM32F4 Discovery
- [x] Verify STM32 UART communication (banner, heartbeat, button messages and echo)
- [x] Detect STM32F407 ST-LINK from inside Docker
- [x] Access Pico 2 UART from inside Docker
- [ ] Optional udev rule for a stable `/dev/rtems-uart` symlink

### RTEMS development environment

- [x] Create RTEMS 7 ARM Dockerfile
- [x] Configure STM32F4 BSP build
- [x] Add RTEMS Waf integration
- [x] Add persistent development container launcher
- [x] Configure repository bind mount
- [x] Configure USB and serial device access
- [x] Build RTEMS ARM toolchain and STM32F4 BSP
- [x] Publish development image to GitHub Container Registry
- [x] Verify GitHub Actions smoke test
- [x] Verify RTEMS STM32F4 application compilation
- [x] Verify ST-LINK detection from container
- [x] Verify Pico 2 UART console from container
- [x] Flash the Lab 01 RTEMS application onto the physical STM32F407 and verify the flash contents with OpenOCD
- [x] Correct the Lab 01 RTEMS task-object configuration and rebuild the application
- [x] Verify the Lab 01 button-controlled LED behaviour on the physical board
- [ ] Complete the GDB debugging exercise on the physical target
- [ ] Verify the Lab 02-04 RTEMS UART packet/console behaviour on the physical target

### Workshop labs

- [x] Lab 01: RTEMS build, flash verification, and button-controlled LED application
- [ ] Lab 01: GDB debugging exercise
- [ ] Lab 02: Cross-compile and validate priority inversion, priority inheritance, and rate-monotonic periods on the STM32F407
- [ ] Lab 03: Cross-compile and validate CCSDS packet handling, UART framing, telecommands, and housekeeping telemetry
- [ ] Lab 03: Run host-side protocol tests on the workshop machine
- [ ] Lab 04: Validate watchdog fault injection, reset-cause reporting, and safe-mode recovery on the bench
- [ ] Lab 05: Start the Docker Compose ground segment and verify the provisioned Grafana dashboard
- [ ] Lab 05: Verify live serial telemetry from the physical OBC

### Documentation

- [x] Initial installation guide
- [x] Docker development environment guide
- [x] Container access and hardware permissions guide
- [x] Lab 02-05 instructions and student recaps added
- [x] Shared OBC packet-profile documentation added
- [ ] Troubleshooting guide
- [ ] Instructor guide

## Maintainers

### Local image build

```bash
docker build -t rtems-obc:local docker/
```

Use the local image:

```bash
RTEMS_IMAGE=rtems-obc:local ./run.sh
```

### Freeze RTEMS source revisions

The Dockerfile accepts commit SHAs for:

- RTEMS Source Builder (RSB).
- RTEMS.
- RTEMS Waf.

Example:

```bash
docker build -t rtems-obc:local \
  --build-arg RSB_REF=<sha> \
  --build-arg RTEMS_REF=<sha> \
  --build-arg RTEMS_WAF_REF=<sha> \
  docker/
```

### GitHub Actions

The Docker workflow:

1. Builds the RTEMS development image.
2. Uses GitHub Actions BuildKit caching to reuse intermediate Docker layers.
3. Pushes a commit-specific image to GHCR.
4. Builds an RTEMS smoke-test application.
5. Verifies the generated executable and `BUILDINFO`.
6. Checks development tools, including Bash, Vim, tree and clear.
7. Promotes the image to `latest` only after successful validation.

The BuildKit cache uses the GitHub Actions cache backend with `mode=max`.

The first build populates the cache. Later builds can reuse unchanged RTEMS toolchain and BSP layers.

The workflow runs automatically on pushes to `main` that modify files under `docker/` or `.github/workflows/docker.yml`. It can also be started manually through GitHub Actions.

### GHCR Package Visibility

After the first successful publication:

1. Open the repository's GitHub Packages section.
2. Open the `rtems-obc-workshop` package.
3. Navigate to Package settings.
4. Change visibility to Public.

Public GHCR packages can be pulled without GitHub authentication.