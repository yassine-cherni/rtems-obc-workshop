#!/usr/bin/env python3
"""Send simple CCSDS telecommands and decode OBC telemetry over the Pico UART."""
from __future__ import annotations

import argparse
import sys
import time
from pathlib import Path

# The common codec is shared with the RTEMS target and Lab 05.
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "common" / "python"))

try:
    import serial
except ImportError as exc:
    raise SystemExit("pyserial is required: python3 -m pip install -r tools/requirements.txt") from exc

from obc_protocol import (
    APID_ACK, APID_HOUSEKEEPING, APID_TELECOMMAND, TYPE_TC, Packet,
    FrameDecoder, decode_housekeeping, encode_frame, encode_packet,
)


def send_command(port: serial.Serial, sequence: int, service: int,
                 subservice: int, payload: bytes = b"") -> None:
    packet = Packet(TYPE_TC, APID_TELECOMMAND, sequence, 0, service,
                    subservice, payload)
    port.write(encode_frame(encode_packet(packet)))
    port.flush()


def describe(packet: Packet) -> None:
    kind = "TC" if packet.packet_type else "TM"
    print(f"{kind} APID=0x{packet.apid:03X} seq={packet.sequence_count} "
          f"time={packet.timestamp_ms}ms service={packet.service}/"
          f"{packet.subservice} payload={packet.payload.hex(' ')}")
    hk = decode_housekeeping(packet)
    if hk is not None:
        print("  HK " + " ".join(f"{key}={value}" for key, value in hk.items()))
    if packet.apid == APID_ACK and len(packet.payload) >= 3:
        status = packet.payload[0]
        echoed = (packet.payload[1] << 8) | packet.payload[2]
        print(f"  ACK status={status} echoed_sequence={echoed}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True,
                        help="Pico 2 Debug Probe serial port")
    parser.add_argument("--baud", type=int, default=115200)
    command_group = parser.add_mutually_exclusive_group()
    command_group.add_argument("--ping", action="store_true", help="send a ping telecommand")
    command_group.add_argument("--inject-fault", action="store_true",
                               help="Lab 04: stop the health worker and trigger watchdog recovery")
    command_group.add_argument("--clear-safe", action="store_true",
                               help="Lab 04: clear the safe-mode latch after recovery")
    parser.add_argument("--led-mask", type=lambda value: int(value, 0),
                        help="set LED mask (0..15; bit 0=green, bit 3=blue)")
    parser.add_argument("--seconds", type=float, default=10.0,
                        help="listen duration (default: 10 seconds)")
    args = parser.parse_args()

    if args.led_mask is not None and not 0 <= args.led_mask <= 15:
        parser.error("--led-mask must be between 0 and 15")

    decoder = FrameDecoder()
    sequence = 1
    with serial.Serial(args.port, args.baud, timeout=0.1, write_timeout=2) as port:
        # Let the USB-UART bridge settle after opening the port.
        time.sleep(0.25)
        if args.ping:
            send_command(port, sequence, 1, 2)
            sequence += 1
            print("Sent ping telecommand")
        elif args.inject_fault:
            send_command(port, sequence, 1, 4, b"\xA5")
            sequence += 1
            print("Sent Lab 04 watchdog fault-injection telecommand")
        elif args.clear_safe:
            send_command(port, sequence, 1, 5, b"\xA5")
            sequence += 1
            print("Sent Lab 04 safe-mode clear telecommand")
        if args.led_mask is not None:
            send_command(port, sequence, 1, 1, bytes([args.led_mask]))
            print(f"Sent LED mask 0x{args.led_mask:X}")

        deadline = time.monotonic() + max(0.0, args.seconds)
        while time.monotonic() < deadline:
            chunk = port.read(256)
            for packet in decoder.feed(chunk):
                describe(packet)

    print(f"Decoder counters: CRC errors={decoder.crc_errors}, "
          f"frame errors={decoder.frame_errors}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
