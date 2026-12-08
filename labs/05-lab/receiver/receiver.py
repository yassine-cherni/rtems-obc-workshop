#!/usr/bin/env python3
"""Dockerized OBC telemetry receiver: replay mode or serial mode."""
from __future__ import annotations

import json
import logging
import os
from pathlib import Path
import time
from datetime import datetime, timezone

import serial
from influxdb_client import InfluxDBClient, Point, WritePrecision
from influxdb_client.client.write_api import SYNCHRONOUS

from obc_protocol import (
    APID_EVENT,
    APID_HOUSEKEEPING,
    FrameDecoder,
    decode_housekeeping,
)

LOG = logging.getLogger("obc-receiver")
MODE = os.getenv("RECEIVER_MODE", "replay").strip().lower()
PORT = os.getenv("SERIAL_PORT", "/dev/obc-uart")
BAUD = int(os.getenv("SERIAL_BAUD", "115200"))
INTERVAL = max(0.1, float(os.getenv("REPLAY_INTERVAL_SECONDS", "1")))
INFLUX_URL = os.getenv("INFLUX_URL", "http://influxdb:8086")
INFLUX_ORG = os.environ["INFLUX_ORG"]
INFLUX_BUCKET = os.environ["INFLUX_BUCKET"]
INFLUX_TOKEN = os.environ["INFLUX_TOKEN"]


def make_hk_point(hk: dict[str, int], source: str) -> Point:
    point = Point("obc_housekeeping").tag("source", source)
    for name, value in hk.items():
        point = point.field(name, int(value))
    return point.time(datetime.now(timezone.utc), WritePrecision.NS)


def make_event_point(payload: bytes, source: str) -> Point:
    reset_flags = int.from_bytes(payload[0:4], "big") if len(payload) >= 4 else 0
    safe_mode = int(payload[4]) if len(payload) >= 5 else 0
    boot_count = int(payload[5]) if len(payload) >= 6 else 0
    watchdog_resets = int(payload[6]) if len(payload) >= 7 else 0
    fault_count = int(payload[7]) if len(payload) >= 8 else 0
    return (
        Point("obc_events")
        .tag("source", source)
        .field("reset_flags", reset_flags)
        .field("safe_mode", safe_mode)
        .field("boot_count", boot_count)
        .field("watchdog_resets", watchdog_resets)
        .field("fault_count", fault_count)
        .field("payload_hex", payload.hex())
        .time(datetime.now(timezone.utc), WritePrecision.NS)
    )


def wait_for_influx(client: InfluxDBClient) -> None:
    while True:
        try:
            health = client.health()
            if str(health.status).lower() == "pass":
                LOG.info("InfluxDB is ready")
                return
        except Exception as exc:  # connection may not be ready during Compose startup
            LOG.info("Waiting for InfluxDB: %s", exc)
        time.sleep(2)


def write_packet(packet, write_api) -> None:
    if packet.apid == APID_HOUSEKEEPING:
        hk = decode_housekeeping(packet)
        if hk is not None:
            write_api.write(bucket=INFLUX_BUCKET, org=INFLUX_ORG,
                             record=make_hk_point(hk, MODE))
    elif packet.apid == APID_EVENT:
        write_api.write(bucket=INFLUX_BUCKET, org=INFLUX_ORG,
                         record=make_event_point(packet.payload, MODE))


def run_replay(write_api) -> None:
    fixture = Path(__file__).with_name("replay.jsonl")
    records = [json.loads(line) for line in fixture.read_text().splitlines() if line.strip()]
    if not records:
        raise RuntimeError("replay fixture is empty")
    previous_reset_count = None
    while True:
        for hk in records:
            write_api.write(bucket=INFLUX_BUCKET, org=INFLUX_ORG,
                            record=make_hk_point(hk, "replay"))
            reset_count = hk["watchdog_resets"]
            if previous_reset_count is None or reset_count != previous_reset_count:
                event_payload = bytes(4) + bytes([
                    hk["safe_mode"], hk["boot_count"] & 0xFF,
                    reset_count & 0xFF, hk["fault_count"] & 0xFF,
                ])
                write_api.write(bucket=INFLUX_BUCKET, org=INFLUX_ORG,
                                record=make_event_point(event_payload, "replay"))
                previous_reset_count = reset_count
            time.sleep(INTERVAL)


def run_serial(write_api) -> None:
    LOG.info("Opening OBC UART %s at %d baud", PORT, BAUD)
    decoder = FrameDecoder()
    with serial.Serial(PORT, BAUD, timeout=0.5) as port:
        LOG.info("Serial receiver started")
        while True:
            chunk = port.read(512)
            if not chunk:
                continue
            for packet in decoder.feed(chunk):
                try:
                    write_packet(packet, write_api)
                except Exception:
                    LOG.exception("Failed to write telemetry packet to InfluxDB")


def main() -> int:
    logging.basicConfig(
        level=os.getenv("LOG_LEVEL", "INFO").upper(),
        format="%(asctime)s %(levelname)s %(name)s: %(message)s",
    )
    if MODE not in {"replay", "serial"}:
        raise SystemExit("RECEIVER_MODE must be 'replay' or 'serial'")

    with InfluxDBClient(url=INFLUX_URL, token=INFLUX_TOKEN, org=INFLUX_ORG) as client:
        wait_for_influx(client)
        with client.write_api(write_options=SYNCHRONOUS) as write_api:
            if MODE == "serial":
                run_serial(write_api)
            else:
                LOG.info("Running replay fixture; no physical OBC is required")
                run_replay(write_api)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
