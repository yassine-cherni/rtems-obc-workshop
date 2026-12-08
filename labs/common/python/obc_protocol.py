"""Workshop CCSDS Space Packet + UART-envelope codec.

The six-byte primary header follows the CCSDS Space Packet Protocol layout.
The UART sync/length/CRC envelope is workshop-specific transport framing; it
is not claimed to be a CCSDS transfer frame.
"""
from __future__ import annotations

from dataclasses import dataclass
import struct
from typing import Optional

SYNC = b"\x1a\xcf\xfc\x1d"
MAX_PACKET = 128
MAX_FRAME = MAX_PACKET + 8
SECONDARY_HEADER_SIZE = 6
APID_HOUSEKEEPING = 0x080
APID_EVENT = 0x081
APID_TELECOMMAND = 0x180
APID_ACK = 0x181
TYPE_TM = 0
TYPE_TC = 1


@dataclass(frozen=True)
class Packet:
    packet_type: int
    apid: int
    sequence_count: int
    timestamp_ms: int
    service: int
    subservice: int
    payload: bytes


def crc16_ccitt_false(data: bytes) -> int:
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def encode_packet(packet: Packet) -> bytes:
    if packet.packet_type not in (TYPE_TM, TYPE_TC):
        raise ValueError("packet_type must be TM(0) or TC(1)")
    if not 0 <= packet.apid <= 0x7FF:
        raise ValueError("APID must fit in 11 bits")
    if not 0 <= packet.sequence_count <= 0x3FFF:
        raise ValueError("sequence_count must fit in 14 bits")
    data = struct.pack(">IBB", packet.timestamp_ms & 0xFFFFFFFF,
                       packet.service & 0xFF, packet.subservice & 0xFF) + packet.payload
    if not data or len(data) > 0x10000:
        raise ValueError("invalid packet data length")
    first = (packet.packet_type << 12) | (1 << 11) | packet.apid
    second = (0x3 << 14) | packet.sequence_count
    return struct.pack(">HHH", first, second, len(data) - 1) + data


def decode_packet(raw: bytes) -> Packet:
    if len(raw) < 12 or len(raw) > MAX_PACKET:
        raise ValueError("invalid CCSDS packet size")
    first, second, length_field = struct.unpack_from(">HHH", raw)
    data_len = length_field + 1
    if (first >> 13) != 0:
        raise ValueError("unsupported CCSDS packet version")
    if not (first & (1 << 11)):
        raise ValueError("workshop profile requires a secondary header")
    if 6 + data_len != len(raw) or data_len < SECONDARY_HEADER_SIZE:
        raise ValueError("CCSDS length field does not match packet size")
    timestamp_ms, service, subservice = struct.unpack_from(">IBB", raw, 6)
    return Packet(
        packet_type=(first >> 12) & 1,
        apid=first & 0x7FF,
        sequence_count=second & 0x3FFF,
        timestamp_ms=timestamp_ms,
        service=service,
        subservice=subservice,
        payload=raw[12:],
    )


def encode_frame(packet: bytes) -> bytes:
    if len(packet) < 12 or len(packet) > MAX_PACKET:
        raise ValueError("packet size outside workshop limit")
    length = struct.pack(">H", len(packet))
    body = length + packet
    return SYNC + body + struct.pack(">H", crc16_ccitt_false(body))


def decode_frame(frame: bytes) -> bytes:
    if len(frame) < 20 or frame[:4] != SYNC:
        raise ValueError("invalid UART frame header")
    packet_len = struct.unpack_from(">H", frame, 4)[0]
    if packet_len > MAX_PACKET or len(frame) != packet_len + 8:
        raise ValueError("invalid UART frame length")
    expected = struct.unpack_from(">H", frame, 6 + packet_len)[0]
    if crc16_ccitt_false(frame[4:6 + packet_len]) != expected:
        raise ValueError("UART frame CRC mismatch")
    return frame[6:6 + packet_len]


class FrameDecoder:
    """Incremental decoder for a serial byte stream."""
    def __init__(self) -> None:
        self.buffer = bytearray()
        self.crc_errors = 0
        self.frame_errors = 0

    def feed(self, chunk: bytes) -> list[Packet]:
        self.buffer.extend(chunk)
        packets: list[Packet] = []
        while True:
            marker = self.buffer.find(SYNC)
            if marker < 0:
                # Keep the longest suffix that could be the start of SYNC.
                keep = min(len(self.buffer), len(SYNC) - 1)
                if keep:
                    del self.buffer[:-keep]
                else:
                    self.buffer.clear()
                break
            if marker:
                del self.buffer[:marker]
            if len(self.buffer) < 6:
                break
            packet_len = struct.unpack_from(">H", self.buffer, 4)[0]
            if packet_len < 12 or packet_len > MAX_PACKET:
                self.frame_errors += 1
                del self.buffer[0]
                continue
            frame_len = packet_len + 8
            if len(self.buffer) < frame_len:
                break
            frame = bytes(self.buffer[:frame_len])
            del self.buffer[:frame_len]
            try:
                packet = decode_packet(decode_frame(frame))
            except ValueError as exc:
                if "CRC" in str(exc):
                    self.crc_errors += 1
                else:
                    self.frame_errors += 1
                continue
            packets.append(packet)
        return packets


def decode_housekeeping(packet: Packet) -> Optional[dict[str, int]]:
    """Decode the fixed Lab 03/04 housekeeping payload, if this is HK."""
    if packet.apid != APID_HOUSEKEEPING or len(packet.payload) < 24:
        return None
    p = packet.payload
    return {
        "uptime_ms": struct.unpack_from(">I", p, 0)[0],
        "rx_good": struct.unpack_from(">I", p, 4)[0],
        "crc_errors": struct.unpack_from(">I", p, 8)[0],
        "commands": struct.unpack_from(">I", p, 12)[0],
        "led_mask": p[16],
        "safe_mode": p[17],
        "boot_count": struct.unpack_from(">H", p, 18)[0],
        "watchdog_resets": struct.unpack_from(">H", p, 20)[0],
        "fault_count": struct.unpack_from(">H", p, 22)[0],
    }
