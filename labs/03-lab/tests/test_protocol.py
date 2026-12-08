import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "common" / "python"))

from obc_protocol import (  # noqa: E402
    APID_TELECOMMAND, FrameDecoder, Packet, TYPE_TC,
    decode_packet, encode_frame, encode_packet,
)


class ProtocolTests(unittest.TestCase):
    def test_packet_round_trip(self):
        original = Packet(TYPE_TC, APID_TELECOMMAND, 0x123, 0x01020304,
                         1, 2, b"\xA5")
        self.assertEqual(decode_packet(encode_packet(original)), original)

    def test_uart_frame_round_trip_incrementally(self):
        packet = encode_packet(Packet(TYPE_TC, APID_TELECOMMAND, 7, 99,
                                      1, 1, b"\x03"))
        frame = encode_frame(packet)
        decoder = FrameDecoder()
        self.assertEqual(decoder.feed(frame[:5]), [])
        received = decoder.feed(frame[5:])
        self.assertEqual(len(received), 1)
        self.assertEqual(received[0].payload, b"\x03")

    def test_crc_detects_corruption(self):
        packet = encode_packet(Packet(TYPE_TC, APID_TELECOMMAND, 9, 100,
                                      1, 2, b""))
        frame = bytearray(encode_frame(packet))
        frame[10] ^= 0x01
        decoder = FrameDecoder()
        self.assertEqual(decoder.feed(bytes(frame)), [])
        self.assertEqual(decoder.crc_errors, 1)


if __name__ == "__main__":
    unittest.main()
