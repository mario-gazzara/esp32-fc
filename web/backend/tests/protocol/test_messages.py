# pyright: standard
import pytest

from app.protocol.frame import Frame, FrameParser
from app.protocol.messages import (
    Battery,
    ChannelMap,
    Config,
    Imu,
    Info,
    Log,
    LogLevel,
    MessageType,
    Rc,
    Status,
    decode,
    encode_battery,
    encode_config,
    encode_hello,
    encode_imu,
    encode_info,
    encode_log,
    encode_rc,
    encode_set_alignment,
    encode_set_channel_map,
    encode_set_deadband,
    encode_set_streams,
    encode_status,
)
from tests.protocol.vectors import VECTORS

TAER = ChannelMap(roll=1, pitch=2, throttle=0, yaw=3, arm=4)

# Un CONFIG valido (allineamento 3, deadband 5 e 10, AETR) da rovinare un byte alla volta.
CONFIG = bytes([3, 5, 10, 0, 1, 2, 3, 4])

RC_CHANNELS = (172, 992, 1811, 992, 172, 1811, 992, 992, 0, 1, 2, 3, 1000, 2000, 2047, 500)

# I valori da cui sono stati costruiti i frame di riferimento.
EXPECTED = {
    "info_v1": Info(1, "esp32-fc"),
    "imu": Imu(123456, (0.0, -0.5, 1.0), (10.0, -2.5, 0.25)),
    "rc": Rc(1000000, RC_CHANNELS, 150),
    "status": Status(1000, 3, 420, 61000),
    "log_warning": Log(LogLevel.WARNING, "gyro 0.5 °/s"),
    "config_3_5_10_aetr": Config(3, 5, 10, ChannelMap(0, 1, 2, 3, 4)),
    "battery": Battery(24350, 2213),
}


def _frame(name: str) -> Frame:
    (frame,) = FrameParser().feed(VECTORS[name])
    assert isinstance(frame, Frame)
    return frame


@pytest.mark.parametrize("name", sorted(EXPECTED))
def test_decode_the_drone_frames(name: str):
    assert decode(_frame(name)) == EXPECTED[name]


def test_encode_the_commands_for_the_drone():
    assert encode_hello() == VECTORS["hello_v1"]
    assert encode_set_streams(100, 50) == VECTORS["set_streams_100_50"]
    assert encode_set_alignment(3) == VECTORS["set_alignment_3"]
    assert encode_set_deadband(5, 10) == VECTORS["set_deadband_5_10"]
    assert encode_set_channel_map(TAER) == VECTORS["set_channel_map_taer"]


def test_encode_the_drone_frames_like_the_firmware():
    assert encode_info(1, "esp32-fc") == VECTORS["info_v1"]
    assert encode_imu(EXPECTED["imu"]) == VECTORS["imu"]
    assert encode_rc(EXPECTED["rc"]) == VECTORS["rc"]
    assert encode_status(EXPECTED["status"]) == VECTORS["status"]
    assert encode_log(EXPECTED["log_warning"]) == VECTORS["log_warning"]
    assert encode_config(EXPECTED["config_3_5_10_aetr"]) == VECTORS["config_3_5_10_aetr"]
    assert encode_battery(EXPECTED["battery"]) == VECTORS["battery"]


def test_unknown_types_are_ignored():
    assert decode(_frame("empty_payload_type_7f")) is None


def test_commands_for_the_drone_are_not_messages_from_it():
    assert decode(_frame("hello_v1")) is None


@pytest.mark.parametrize(
    "type_",
    [
        MessageType.IMU,
        MessageType.RC,
        MessageType.STATUS,
        MessageType.CONFIG,
        MessageType.BATTERY,
    ],
)
def test_a_payload_of_the_wrong_length_is_ignored(type_: MessageType):
    assert decode(Frame(type_, bytes(5))) is None


@pytest.mark.parametrize("payload", [CONFIG[:1], CONFIG[:3], CONFIG + b"\x05"])
def test_a_config_of_an_old_or_wrong_length_is_ignored(payload: bytes):
    assert decode(Frame(MessageType.CONFIG, payload)) is None


@pytest.mark.parametrize(
    ("index", "value"),
    [
        (0, 8),  # allineamento
        (1, 101),  # deadband
        (2, 101),  # yaw_deadband
        (7, 16),  # arm su un canale che non esiste
        (7, 0),  # arm sullo stesso canale del roll
    ],
)
def test_a_config_out_of_range_is_ignored(index: int, value: int):
    payload = bytearray(CONFIG)
    payload[index] = value

    assert decode(Frame(MessageType.CONFIG, bytes(payload))) is None


def test_a_config_at_the_limits_is_accepted():
    payload = bytes([7, 100, 100, 15, 14, 13, 12, 11])

    assert decode(Frame(MessageType.CONFIG, payload)) == Config(
        7, 100, 100, ChannelMap(15, 14, 13, 12, 11)
    )


def test_the_default_channel_map_is_aetr_with_arm_on_ch5():
    assert ChannelMap() == ChannelMap(roll=0, pitch=1, throttle=2, yaw=3, arm=4)


@pytest.mark.parametrize(
    ("name", "valid"),
    [
        ("set_channel_map_taer", True),
        ("set_channel_map_duplicate", False),
        ("set_channel_map_16", False),
    ],
)
def test_the_channel_map_vectors_are_checked_like_the_firmware(name: str, valid: bool):
    frame = _frame(name)

    assert frame.type == MessageType.SET_CHANNEL_MAP
    assert ChannelMap(*frame.payload).is_valid() is valid


def test_the_out_of_range_deadband_vector_has_the_command_layout():
    # Il drone lo deve scartare; qui si controlla solo che il frame sia quello giusto.
    assert _frame("set_deadband_101") == Frame(MessageType.SET_DEADBAND, bytes([101, 0]))


def test_a_log_with_an_unknown_level_is_ignored():
    assert decode(Frame(MessageType.LOG, b"\x09ciao")) is None


def test_a_long_log_is_cut_without_splitting_a_character():
    # 253 "a" + "°" (2 byte) = 255: il ° sta a cavallo del limite di 254.
    raw = encode_log(Log(LogLevel.DEBUG, "a" * 253 + "°"))

    assert decode(_frame_of(raw)) == Log(LogLevel.DEBUG, "a" * 253)


def _frame_of(raw: bytes) -> Frame:
    (frame,) = FrameParser().feed(raw)
    assert isinstance(frame, Frame)
    return frame
