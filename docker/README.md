
# RTEMS 7 Development Environment

The RTEMS OBC Workshop uses a persistent Docker development environment.

The published image:

`ghcr.io/yassine-cherni/rtems-obc-workshop:latest`

contains:

- RTEMS 7 ARM cross-compilation toolchain
- RTEMS 7 kernel and `arm/stm32f4` BSP
- RTEMS Waf build system
- `rtems-build` helper
- OpenOCD
- ST-Link utilities
- Picocom

The workshop repository is mounted into the container at `/work`.

Application source code, documentation and build outputs remain on the host.

## 1. Requirements

The supported setup is a native Linux host with:

- Docker Engine
- Git
- USB access to the STM32F4 Discovery ST-Link
- Raspberry Pi Debug Probe connected to the host

The published GHCR package must be public for anonymous image downloads.

This setup uses Docker's privileged mode and assumes a rootful Docker daemon.
Rootless Docker and Docker Desktop may require a different hardware-passthrough configuration.

## 2. Installation

Clone the repository:

```bash
git clone https://github.com/yassine-cherni/rtems-obc-workshop.git

cd rtems-obc-workshop
```

Make the launcher executable:

```bash
chmod +x run.sh
```

Start the development environment:

```bash
./run.sh
```

The launcher:

1. Pulls the latest published image.
2. Creates the persistent container if it does not exist.
3. Mounts the repository at `/work`.
4. Exposes the host `/dev` device tree to the container.
5. Preserves the host user's UID and supplementary groups.
6. Opens an interactive Bash shell inside the container.

The repository is available at:

```bash
/work
```

## 3. Persistent Container

The development container is named:

```text
rtems-obc-workshop
```

It is not deleted when you exit Bash.

To reconnect:

```bash
./run.sh
```

To use the locally cached image without pulling:

```bash
./run.sh --no-pull
```

To inspect its status:

```bash
./run.sh --status
```

To stop the container without deleting it:

```bash
./run.sh --stop
```

To update the image and recreate the container:

```bash
./run.sh --recreate
```

Before recreating, the launcher saves the old container's writable filesystem as a local backup image:

```text
rtems-obc-workshop:backup-<timestamp>
```

The `/work` bind mount is stored directly on the host and is not part of that backup because it already persists independently.

**Important:** Changes in `/work` survive container removal. Changes made elsewhere inside the container survive ordinary stopping and restarting, but should be backed up before deleting or recreating the container.

## 4. Working with RTEMS

Enter a workshop application directory containing a `wscript`:

```bash
cd /work/path/to/rtems-lab
```

Build:

```bash
rtems-build
```

The generated executable is normally located at:

```text
build/arm-rtems7-stm32f4/hello.exe
```

Inspect the executable:

```bash
arm-rtems7-size build/arm-rtems7-stm32f4/hello.exe
```

Run the debugger:

```bash
arm-rtems7-gdb build/arm-rtems7-stm32f4/hello.exe
```

Inspect the RTEMS source revisions used to build the image:

```bash
cat /opt/rtems/app-support/BUILDINFO
```

The `rtems-build` helper copies the Waf support files into the current application directory and configures the STM32F4 BSP.

## 5. Hardware Access

The container is launched with:

```bash
--privileged
--volume /dev:/dev
```

This provides access to the host's USB device nodes and serial-device symlinks.

It is intentionally broad. Only use this privileged environment with the trusted workshop image.

### 5.1 Raspberry Pi Debug Probe UART

Check available serial devices:

```bash
ls -l /dev/serial/by-id/
```

Start the serial console:

```bash
picocom -b 115200 \
  /dev/serial/by-id/usb-Raspberry_Pi_Debugprobe*-if01
```

Exit Picocom:

```text
Ctrl-A
Ctrl-X
```

The serial port is exposed directly from the host.

### 5.2 STM32F4 Discovery ST-Link

Check that the ST-Link is detected:

```bash
st-info --probe
```

Flash an RTEMS application:

```bash
openocd \
  -f interface/stlink.cfg \
  -f target/stm32f4x.cfg \
  -c "program build/arm-rtems7-stm32f4/hello.exe verify reset exit"
```

Both OpenOCD and the ST-Link utilities run inside the container.

### 5.3 Hardware Permissions

The launcher passes the host user's supplementary group IDs to the container.

If serial or ST-Link access is denied:

```bash
id
ls -l /dev/serial/by-id/
ls -l /dev/bus/usb/
```

Check the device's host ownership and permissions. The host user must have permission to access the relevant device. Host udev rules determine device-node ownership and permissions.

If you change your host group membership, log out and back in before restarting the development environment.

## 6. Container Persistence and Source Code

The repository is mounted read-write:

```text
Host:
rtems-obc-workshop/

Container:
/work/
```

For example:

```text
Host:
firmware/my-lab/src/main.c

Container:
/work/firmware/my-lab/src/main.c
```

Edits inside `/work` are immediately visible on the host.

This allows you to use your normal editor, Git client and terminal while compiling and debugging inside the container.

Do not use `docker run --rm` for the persistent development environment.

## 7. Maintainers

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

- RSB
- RTEMS
- RTEMS Waf

Example:

```bash
docker build -t rtems-obc:local \
  --build-arg RSB_REF=<sha> \
  --build-arg RTEMS_REF=<sha> \
  --build-arg RTEMS_WAF_REF=<sha> \
  docker/
```

### GitHub Actions

The workflow:

1. Builds the RTEMS toolchain image.
2. Pushes a commit-specific image to GHCR.
3. Builds the smoke-test application.
4. Verifies the resulting executable and BUILDINFO.
5. Updates the `latest` tag only after successful testing.

Expect approximately 40–90 minutes for a fresh toolchain build.

### GHCR Package Visibility

After the first successful publication:

1. Open the repository's GitHub Packages section.
2. Open the `rtems-obc-workshop` package.
3. Navigate to Package settings.
4. Change visibility to Public.

Public GHCR packages can be pulled without GitHub authentication.


