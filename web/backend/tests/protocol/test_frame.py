# pyright: standard
import pytest

from app.protocol.frame import (
    MAX_PAYLOAD,
    MAX_TEXT_LINE,
    Frame,
    FrameParser,
    TextLine,
    crc8,
    encode_frame,
)
from tests.protocol.vectors import VECTORS


def test_crc8_standard_vector():
    assert crc8(b"123456789") == 0xBC


@pytest.mark.parametrize("name", sorted(VECTORS))
def test_the_parser_finds_every_vector(name: str):
    raw = VECTORS[name]

    assert FrameParser().feed(raw) == [Frame(raw[2], raw[3:-1])]


@pytest.mark.parametrize("name", sorted(VECTORS))
def test_encode_frame_matches_every_vector(name: str):
    raw = VECTORS[name]

    assert encode_frame(raw[2], raw[3:-1]) == raw


def test_bytes_arriving_one_at_a_time_give_the_same_frames():
    stream = VECTORS["rc"] + VECTORS["status"] + VECTORS["log_warning"]
    parser = FrameParser()

    found = [item for byte in stream for item in parser.feed(bytes([byte]))]

    assert found == FrameParser().feed(stream)
    assert len(found) == 3


def test_text_before_a_frame_comes_out_as_lines():
    text = "Calibrazione giroscopio...\r\nOffset gyro: 0.5 °/s\n".encode()

    found = FrameParser().feed(text + VECTORS["status"])

    assert found == [
        TextLine("Calibrazione giroscopio..."),
        TextLine("Offset gyro: 0.5 °/s"),
        Frame(0x84, VECTORS["status"][3:-1]),
    ]


def test_a_frame_with_a_wrong_crc_is_dropped_and_the_next_one_arrives():
    broken = bytearray(VECTORS["imu"])
    broken[10] ^= 0x01

    found = FrameParser().feed(bytes(broken) + VECTORS["hello_v1"])

    assert found == [Frame(0x01, b"\x01")]


def test_a_line_without_newline_is_delivered_when_too_long():
    found = FrameParser().feed(b"a" * (MAX_TEXT_LINE + 5) + b"\n")

    assert found == [TextLine("a" * MAX_TEXT_LINE), TextLine("aaaaa")]


def test_a_payload_too_big_is_refused():
    with pytest.raises(ValueError):
        encode_frame(0x85, bytes(MAX_PAYLOAD + 1))
