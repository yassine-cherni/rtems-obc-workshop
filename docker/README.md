# RTEMS 7 Development Environment

The RTEMS OBC Workshop uses a persistent Docker development environment based on Void Linux.

The published image:

```text
ghcr.io/yassine-cherni/rtems-obc-workshop:latest
```

contains:

- RTEMS 7 ARM cross-compilation toolchain (GCC, GDB, Binutils and Newlib).
- RTEMS 7 kernel and `arm/stm32f4` Board Support Package (BSP).
- RTEMS Waf build system and RTEMS Waf support.
- `rtems-build` helper.
- OpenOCD.
- ST-Link utilities.
- Picocom.
- Bash, Git, Vim, Make, Ninja and Python 3.
- `tree` and `clear` terminal utilities.

The workshop repository is mounted into the container at `/work`.

Application source code, documentation and build outputs remain on the host.

## 1. Requirements

The supported setup is a native Linux host with:

- Docker Engine.
- Git.
- USB access to the STM32F4 Discovery ST-Link.
- Raspberry Pi Debug Probe connected to the host.

The published GHCR package must be public for anonymous image downloads.

This setup uses Docker's privileged mode and assumes a rootful Docker daemon. Rootless Docker and Docker Desktop may require a different hardware-passthrough configuration.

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
2. Creates a persistent container if one does not exist.
3. Sets the container hostname to `ws`.
4. Mounts the repository at `/work`.
5. Exposes the host `/dev` device tree to the container.
6. Runs the development shell using the invoking host user's UID and GID.
7. Passes the host user's supplementary group IDs into the container.
8. Opens an interactive Bash shell.

The container runs the interactive shell as the invoking host user by default, not root.

### 2.1 Terminal prompt

The interactive Bash configuration provides a prompt displaying the username, container hostname and current directory.

Example:

```text
ros2@ws:/work$
```

When changing directories:

```text
ros2@ws:/opt/rtems/7$
```

Typing `cd` without arguments returns to the workshop repository:

```bash
cd
pwd
```

Expected:

```text
/work
```

The `tree` and `clear` commands are also available.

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

**Important:** If you delete and clone the repository again at the same filesystem path, recreate the container:

```bash
./run.sh --recreate
```

This refreshes the existing bind mount to the newly cloned repository.

Changes in `/work` survive container removal. Changes made elsewhere inside the container survive ordinary stopping and restarting, but should be backed up before deleting or recreating the container.

## 4. User and Administrative Access

### 4.1 Default development user

The default interactive shell uses the host user's numeric UID and GID.

This keeps files generated inside `/work` accessible to the host user.

Normal workshop operations do not require root:

- Compiling RTEMS applications.
- Running OpenOCD.
- Accessing ST-Link.
- Using Picocom.
- Communicating with the Raspberry Pi Debug Probe.
- Inspecting build outputs.

### 4.2 Optional root shell

Root is available for administrative operations such as installing additional packages.

Open a root shell from the host:

```bash
docker exec -u 0:0 -it \
  -w /work \
  rtems-obc-workshop \
  bash --rcfile /tmp/.bashrc -i
```

The prompt will become:

```text
root@ws:/work#
```

Install an additional package:

```bash
xbps-install -Sy package-name
```

There is no need to use `sudo` when already running as root.

Exit the root shell:

```bash
exit
```

The normal development environment remains non-root by default.

**Note:** Packages installed interactively are not automatically included in a newly published Docker image. To make a package permanently available to all participants, add it to the Dockerfile and rebuild the image.

## 5. Working with RTEMS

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

The `rtems-build` helper prepares the RTEMS Waf support files and configures the STM32F4 BSP for the current application.

## 6. Hardware Access

The container is launched with:

```bash
--privileged
--volume /dev:/dev
```

It also receives the invoking host user's supplementary group IDs through Docker `--group-add`.

This provides access to the host's USB device nodes and serial-device symlinks.

The privileged configuration is intentionally retained for this local hardware workshop. Use this environment only with trusted workshop code and participants.

### 6.1 Raspberry Pi Debug Probe UART

Check available serial devices:

```bash
ls -l /dev/serial/by-id/
```

The Raspberry Pi Debug Probe normally appears as:

```text
/dev/serial/by-id/usb-Raspberry_Pi_Debugprobe...-if01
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

### 6.2 STM32F4 Discovery ST-Link

Check that the ST-Link is detected:

```bash
st-info --probe
```

Flash an RTEMS application using OpenOCD:

```bash
openocd \
  -f interface/stlink.cfg \
  -f target/stm32f4x.cfg \
  -c "program build/arm-rtems7-stm32f4/hello.exe verify reset exit"
```

Both OpenOCD and the ST-Link utilities run inside the container.

### 6.3 Hardware Permissions

The launcher forwards the host user's supplementary numeric group IDs.

Check your host permissions:

```bash
id
id -nG
ls -l /dev/ttyACM*
ls -l /dev/serial/by-id/
ls -l /dev/bus/usb/
```

If serial devices are owned by the `dialout` group, ensure your host account belongs to it:

```bash
getent group dialout
```

A host administrator can add the account:

```bash
usermod -aG dialout USERNAME
```

Replace `USERNAME` with the actual host username.

Log out and back in so the new group membership becomes active.

Then recreate the persistent container so Docker receives the updated supplementary groups:

```bash
./run.sh --recreate
```

If device nodes are owned by another group, grant the host account membership in that actual device group instead.

Host udev rules determine device-node ownership and permissions.

### 6.4 Verified Hardware Configuration

The workshop hardware setup consists of:

| Device | Function |
|---|---|
| STM32F407 Discovery | RTEMS target |
| On-board ST-Link V2 | Programming and debugging |
| Raspberry Pi Pico 2 | Debug Probe firmware and USB-UART bridge |
| Void Linux workstation | Docker host and development environment |

The serial console uses 115200 baud, 8 data bits, no parity and 1 stop bit.

## 7. Container Persistence and Source Code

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

## 8. Maintainers

### 8.1 Local image build

```bash
docker build -t rtems-obc:local docker/
```

Use the local image:

```bash
RTEMS_IMAGE=rtems-obc:local ./run.sh
```

### 8.2 Freeze RTEMS source revisions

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

The exact revisions used are recorded in:

```text
/opt/rtems/app-support/BUILDINFO
```

### 8.3 GitHub Actions

The workflow builds and publishes the RTEMS development image.

It:

1. Checks out the repository.
2. Sets up Docker Buildx.
3. Builds the RTEMS toolchain and BSP image.
4. Uses GitHub Actions BuildKit caching to reuse Docker build layers between runs.
5. Pushes a commit-specific image to GHCR.
6. Builds the RTEMS smoke-test application.
7. Checks the resulting executable and `BUILDINFO`.
8. Verifies the development utilities, including Bash, Vim, tree and clear.
9. Updates the `latest` tag only after all validation steps pass.

The BuildKit cache uses:

```yaml
cache-from: type=gha,scope=rtems-obc-workshop
cache-to: type=gha,scope=rtems-obc-workshop,mode=max,ignore-error=true
```

The first build after enabling caching populates the cache. Subsequent builds can reuse unchanged layers instead of rebuilding the entire RTEMS toolchain and BSP.

A fresh build without a reusable cache can take approximately 40–90 minutes.

The workflow runs automatically on pushes to `main` that modify files under `docker/` or the workflow itself. It can also be started manually through GitHub Actions.

### 8.4 GHCR Package Visibility

After the first successful publication:

1. Open the repository's GitHub Packages section.
2. Open the `rtems-obc-workshop` package.
3. Navigate to Package settings.
4. Change visibility to Public.

Public GHCR packages can be pulled without GitHub authentication.

## 9. Additional Documentation

For additional details about user permissions, USB access, serial devices and optional root administration, see:

[Container access and hardware permissions](docs/container-access.md)
