# Lab 05 student recap: OBC ground segment and live dashboard

## System architecture

```text
STM32F407 OBC
    │ CCSDS Space Packets inside workshop UART frames
    ▼
Pico 2 USB-UART bridge
    │ USB serial device passed into container
    ▼
Python telemetry receiver (Docker)
    │ decoded housekeeping + events
    ▼
InfluxDB 2.x (Docker)
    │ Flux queries
    ▼
Grafana (Docker) ───────► Browser on host or LAN
```

All ground-segment services run in Docker Compose. The browser runs normally on the host or a second computer; it does not run in the container. X11 is not involved.

## Why replay mode exists

Replay mode feeds a repeating telemetry scenario into InfluxDB without a physical OBC. This makes the dashboard usable during instruction, development and CI, even when hardware is unavailable. Serial mode uses the same decoder and data schema with live packets from the Pico 2 bridge.

## Measurements

The receiver stores two measurements:

- `obc_housekeeping`: uptime, received packets, CRC errors, command count, LED mask, safe-mode flag, boot count, watchdog resets and fault count.
- `obc_events`: reset flags and recovery state extracted from OBC event packets.

Each record is timestamped when it is received by the ground station. The on-board uptime remains a field in housekeeping. These are different clocks: receive time represents the ground segment's observation time; uptime is the OBC's own elapsed time since boot.

## Grafana and networking

Grafana is exposed on host TCP port 3000. Local access uses `http://localhost:3000`; another computer on the same LAN uses `http://HOST_LAN_IP:3000`. InfluxDB is not exposed on a host port and can only be reached by the other Compose services.

The supplied binding is for a trusted workshop LAN, not public Internet access. Remote access should use a VPN or a TLS reverse proxy with authentication. Do not expose the default credentials or unauthenticated HTTP directly to the Internet.

## What this lab demonstrates

- separating flight-side telemetry generation from ground-side visualization;
- decoding a binary packet stream in a host service;
- storing time-series housekeeping and event data;
- viewing counters, state changes and recovery events over time;
- running a repeatable dashboard stack without requiring X11 or a physical board.
