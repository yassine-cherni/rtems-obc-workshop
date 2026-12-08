# Lab 05: Dockerized ground segment with InfluxDB and Grafana

This lab builds a small ground-segment monitoring system for the OBC. A Python receiver reads the Lab 03/04 CCSDS packet stream (or replays a recorded-style telemetry fixture), decodes housekeeping and event packets, and writes measurements to InfluxDB. Grafana loads a provisioned dashboard automatically.

**The whole ground segment runs in Docker Compose on the host.** No X11 server is required. Grafana is a web application; open it in a browser on the host or another machine. The RTEMS development container is not used by this lab.

## 1. Requirements

- Docker Engine with the Docker Compose v2 plugin on the host.
- A browser on the host or another machine on the same LAN.
- For live hardware mode: the Pico 2 Debug Probe USB serial device and permission to access it.

Verify Compose is available:

```bash
docker compose version
```

## 2. Configure the stack

On the host, from the repository root:

```bash
cd labs/05-lab
cp .env.example .env
```

Edit `.env` and set unique values for `INFLUX_PASSWORD`, `INFLUX_TOKEN` and `GRAFANA_ADMIN_PASSWORD`. The example values are for a classroom exercise only.

The default receiver mode is `replay`. It generates a repeating OBC telemetry scenario, so the dashboard works even when no STM32 board is attached.

## 3. Start the services

From `labs/05-lab`:

```bash
docker compose up --build -d
docker compose ps
docker compose logs -f receiver
```

The stack contains:

| Service | Purpose | Network exposure |
|---|---|---|
| `receiver` | Python replay or UART decoder; writes telemetry | Internal Docker network only |
| `influxdb` | Stores housekeeping and event measurements | Internal Docker network only |
| `grafana` | Web dashboard | Host TCP port 3000 by default |

Open Grafana on the host:

```text
http://localhost:3000
```

Sign in with the `GRAFANA_ADMIN_USER` and `GRAFANA_ADMIN_PASSWORD` values from `.env`. The `RTEMS OBC Ground Segment` dashboard is provisioned automatically.

## 4. Open Grafana from another machine

The Compose port binding defaults to `0.0.0.0:3000`, so Grafana listens on the host's network interfaces. Find the host's LAN IP and open this address from another browser on the same network:

```text
http://HOST_LAN_IP:3000
```

Replace `HOST_LAN_IP` with the IP address of the computer running Docker. Allow inbound TCP port 3000 in the host firewall only for the workshop LAN if firewall rules are enabled.

> **Exposure warning:** this configuration is for a trusted, isolated workshop LAN. Do not forward port 3000 directly to the public Internet. For remote access, use a VPN or a properly configured HTTPS reverse proxy with authentication and firewall restrictions. Change every example credential first. InfluxDB is not published on a host port.

You can restrict the bind address by setting `GRAFANA_BIND=127.0.0.1` in `.env` when only local browser access is needed.

## 5. Switch from replay to the physical OBC

First ensure Lab 03 or Lab 04 firmware is flashed and the Pico 2 UART wiring is connected:

| Pico 2 Debug Probe | STM32F407 Discovery |
|---|---|
| GP4 / UART TX | PA3 / USART2 RX |
| GP5 / UART RX | PA2 / USART2 TX |
| GND | GND |

Close picocom and every other program that might have the serial port open. Resolve the stable by-id link to its device node:

```bash
ls -l /dev/serial/by-id/
readlink -f /dev/serial/by-id/usb-Raspberry_Pi_Debugprobe*-if01
```

Edit `.env`:

```dotenv
RECEIVER_MODE=serial
SERIAL_DEVICE=/dev/ttyACM0
SERIAL_GID=20
```

Replace `/dev/ttyACM0` with the resolved device path. Set `SERIAL_GID` to the device's group ID, obtained with. Also set `HOST_UID` and `HOST_GID` to the values printed by `id -u` and `id -g` on the host, so the receiver runs as your normal user with the serial group added as a supplementary group:

```bash
stat -c '%g' /dev/ttyACM0
id -u
id -g
```

Then recreate the receiver:

```bash
docker compose up -d --build --force-recreate receiver
docker compose logs -f receiver
```

The receiver container gets only the selected serial device. InfluxDB and Grafana remain on the private Compose network.

## 6. Dashboard contents

The provisioned dashboard includes:

- OBC uptime;
- received packet count;
- CRC error count;
- watchdog reset count;
- received-packet, CRC-error and telecommand counters over time;
- safe-mode state timeline;
- watchdog and fault-recovery event history.

The values come from the fixed 24-byte Lab 03/04 housekeeping payload. CPU load, stack high-water marks and temperature are deliberately not shown because those fields are not yet measured and transmitted by the target firmware.

## 7. Validate and stop

Check receiver logs:

```bash
docker compose logs --tail=100 receiver
```

Stop the stack but preserve database data:

```bash
docker compose down
```

Remove the stack and its stored telemetry data:

```bash
docker compose down -v
```

The second command permanently deletes the InfluxDB and Grafana volumes.

## Troubleshooting

| Symptom | Check |
|---|---|
| Grafana does not load | Check `docker compose ps`, host firewall and port 3000 |
| Dashboard has no data | Check receiver logs and that InfluxDB finished initialization |
| Receiver cannot connect to InfluxDB | Ensure `INFLUX_ORG`, `INFLUX_BUCKET` and `INFLUX_TOKEN` match in `.env`; restart the stack after changing them |
| Serial mode says permission denied | Set `SERIAL_GID` to the device's numeric group ID and ensure the device is mounted into the container |
| Serial mode receives no packets | Check GP4→PA3, GP5→PA2, common GND, 115200 baud, flashed Lab 03/04 firmware and that no other process owns the serial port |
| Grafana works only on the Docker host | Confirm `GRAFANA_BIND=0.0.0.0`, host firewall rules and that the second browser uses the Docker host's LAN IP |
| Old data remains after replay restart | Expected: InfluxDB uses a persistent named volume; use `docker compose down -v` to reset classroom data |
