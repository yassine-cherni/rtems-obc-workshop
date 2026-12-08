# RTEMS OBC Workshop

Hands-on RTEMS 7 workshop on the STM32F407 Discovery. Six progressive labs covering the RTEMS build chain, real-time scheduling, fault tolerance, and the development of a mini spacecraft On-Board Computer (OBC).

The workshop uses a Raspberry Pi Pico 2 running Debug Probe firmware as a USB serial console and an STM32F407 Discovery as the target platform.

Developed on Void Linux using a reproducible Docker-based RTEMS 7 development environment.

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

## Firmware

- [`firmware/hello-uart`](firmware/hello-uart): bare-metal USART2 test featuring a startup banner, heartbeat, button counter, and UART echo.

## Workshop labs

| Lab | Topic | Description |
|---|---|---|
| 01 | [Build chain](labs/01-lab/README.md) | RTEMS toolchain, BSP configuration, compilation and linking. Button controlled LED counter. Explanations in [STUDENT-recap.md](labs/01-lab/STUDENT-recap.md) |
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
- [ ] Flash an RTEMS application onto the physical STM32F407
- [ ] Verify physical RTEMS boot
- [ ] Verify RTEMS UART output from the physical target
- [ ] Verify OpenOCD debugging on the physical target

### Workshop labs

- [ ] Lab 01: Build chain
- [ ] Lab 02: First boot
- [ ] Lab 03: Scheduling and jitter
- [ ] Lab 04: Priority inversion
- [ ] Lab 05: Mini OBC
- [ ] Lab 06: Fault tolerance

### Documentation

- [x] Initial installation guide
- [x] Docker development environment guide
- [x] Container access and hardware permissions guide
- [ ] Troubleshooting guide
- [ ] Instructor guide
- [ ] Lab instructions and exercises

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
