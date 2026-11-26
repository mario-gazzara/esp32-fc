# pyright: standard
import struct

import pytest

from app.protocol.frame import Frame, FrameParser
from app.protocol.messages import (
    AxisTuning,
    Battery,
    BlackboxAxis,
    BlackboxData,
    BlackboxRead,
    BlackboxSample,
    BlackboxStatus,
    ChannelMap,
    Config,
    Imu,
    Info,
    Log,
    LogLevel,
    MessageType,
    Rc,
    Status,
    Tuning,
    decode,
    encode_battery,
    encode_blackbox_data,
    encode_blackbox_read,
    encode_blackbox_status,
    encode_calibrate_gyro,
    encode_config,
    encode_hello,
    encode_imu,
    encode_info,
    encode_log,
    encode_rc,
    encode_set_alignment,
    encode_set_channel_map,
    encode_set_deadband,
    encode_set_motor_direction,
    encode_set_streams,
    encode_set_tuning,
    encode_status,
)
from tests.protocol.vectors import VECTORS

TAER = ChannelMap(roll=1, pitch=2, throttle=0, yaw=3, arm=4, record=5)

# I valori del vettore set_tuning.
TUNING = Tuning(
    AxisTuning(1.5, 20, 0.015625, 670),
    AxisTuning(1.75, 21, 0.0234375, 600),
    AxisTuning(1.5, 20, 0, 400),
)

# Un CONFIG valido (allineamento 3, deadband 5 e 10, AETR, TUNING) da rovinare un byte alla volta.
CONFIG = bytes([3, 5, 10, 0, 1, 2, 3, 4, 5]) + struct.pack("<" + "fffH" * 3, *TUNING.values)

# I campioni da cui è costruito il vettore blackbox_data (come BLACKBOX_SAMPLES nel
# firmware): nel primo gyro del pitch, P dello yaw e motore 4 sono fuori scala.
BLACKBOX_SAMPLES = (
    BlackboxSample(
        123456,
        BlackboxAxis(200.0, 187.3, 0.0185, -0.0042, 0.0123),
        BlackboxAxis(-50.0, 5000.0, 0.0, 0.0, 0.0),
        BlackboxAxis(0.0, -1.5, -4.0, 0.25, 0.0),
        (0.25, 0.5, 1.0, -0.1),
    ),
    BlackboxSample(
        124456,
        BlackboxAxis(0, 0, 0, 0, 0),
        BlackboxAxis(0, 0, 0, 0, 0),
        BlackboxAxis(0, 0, 0, 0, 0),
        (0, 0, 0, 0),
    ),
)

# Gli stessi, come arrivano: i fuori scala al limite.
BLACKBOX_DECODED = (
    BlackboxSample(
        123456,
        BlackboxAxis(200.0, 187.3, 0.0185, -0.0042, 0.0123),
        BlackboxAxis(-50.0, 3276.7, 0.0, 0.0, 0.0),
        BlackboxAxis(0.0, -1.5, -3.2768, 0.25, 0.0),
        (0.25, 0.5, 1.0, 0.0),
    ),
    BLACKBOX_SAMPLES[1],
)

RC_CHANNELS = (172, 992, 1811, 992, 172, 1811, 992, 992, 0, 1, 2, 3, 1000, 2000, 2047, 500)

# I valori da cui sono stati costruiti i frame di riferimento.
EXPECTED = {
    "info_v1": Info(1, "esp32-fc"),
    "imu": Imu(123456, (0.0, -0.5, 1.0), (10.0, -2.5, 0.25)),
    "rc": Rc(1000000, RC_CHANNELS, 150),
    "status": Status(1000, 3, 420, 61000),
    "log_warning": Log(LogLevel.WARNING, "gyro 0.5 °/s"),
    "config_3_5_10_aetr_tuning": Config(3, 5, 10, ChannelMap(0, 1, 2, 3, 4, 5), TUNING),
    "battery": Battery(24350, 2213),
    "blackbox_status": BlackboxStatus(7, 3650, 4095, 1000, False),
    "blackbox_data": BlackboxData(7, 100, BLACKBOX_DECODED),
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
    assert encode_set_motor_direction(1, True) == VECTORS["set_motor_direction_1_reversed"]
    assert encode_set_tuning(TUNING) == VECTORS["set_tuning"]
    assert encode_blackbox_read(BlackboxRead(7, 100, 250)) == VECTORS["blackbox_read"]
    assert encode_calibrate_gyro() == VECTORS["calibrate_gyro"]


def test_encode_the_drone_frames_like_the_firmware():
    assert encode_info(1, "esp32-fc") == VECTORS["info_v1"]
    assert encode_imu(EXPECTED["imu"]) == VECTORS["imu"]
    assert encode_rc(EXPECTED["rc"]) == VECTORS["rc"]
    assert encode_status(EXPECTED["status"]) == VECTORS["status"]
    assert encode_log(EXPECTED["log_warning"]) == VECTORS["log_warning"]
    config = EXPECTED["config_3_5_10_aetr_tuning"]
    assert encode_config(config) == VECTORS["config_3_5_10_aetr_tuning"]
    assert encode_battery(EXPECTED["battery"]) == VECTORS["battery"]
    assert encode_blackbox_status(EXPECTED["blackbox_status"]) == VECTORS["blackbox_status"]
    data = BlackboxData(7, 100, BLACKBOX_SAMPLES)
    assert encode_blackbox_data(data) == VECTORS["blackbox_data"]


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
        MessageType.BLACKBOX_STATUS,
    ],
)
def test_a_payload_of_the_wrong_length_is_ignored(type_: MessageType):
    assert decode(Frame(type_, bytes(5))) is None


@pytest.mark.parametrize(
    "payload",
    [
        bytes(4),  # manca l'intestazione
        bytes([7, 0, 0, 0, 2]) + bytes(42),  # dice 2 campioni, ne porta 1
        bytes([7, 0, 0, 0, 6]) + bytes(6 * 42),  # più di 5 campioni
    ],
)
def test_a_blackbox_data_that_does_not_add_up_is_ignored(payload: bytes):
    assert decode(Frame(MessageType.BLACKBOX_DATA, payload)) is None


# CONFIG[:9]: un firmware senza la taratura; il quarto, senza il canale di registrazione.
@pytest.mark.parametrize(
    "payload", [CONFIG[:1], CONFIG[:3], CONFIG[:9], CONFIG[:8] + CONFIG[9:], CONFIG + b"\x05"]
)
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
        (8, 16),  # registrazione su un canale che non esiste
        (8, 4),  # registrazione sullo stesso canale dell'arm
        (12, 0x41),  # P del roll a 24 (byte alto del float)
        (12, 0xBF),  # P del roll a -1.5
    ],
)
def test_a_config_out_of_range_is_ignored(index: int, value: int):
    payload = bytearray(CONFIG)
    payload[index] = value

    assert decode(Frame(MessageType.CONFIG, bytes(payload))) is None


def test_a_config_at_the_limits_is_accepted():
    # 0.2 in float32 è 0.2000000030: deve passare lo stesso, come nel firmware.
    payload = bytes([7, 100, 100, 15, 14, 13, 12, 11, 10]) + struct.pack(
        "<" + "fffH" * 3, 10, 100, 0.2, 2000, 0, 0, 0, 0, 10, 100, 0.2, 2000
    )
    tuning = Tuning(
        AxisTuning(10, 100, 0.2, 2000), AxisTuning(0, 0, 0, 0), AxisTuning(10, 100, 0.2, 2000)
    )

    assert decode(Frame(MessageType.CONFIG, payload)) == Config(
        7, 100, 100, ChannelMap(15, 14, 13, 12, 11, 10), tuning
    )


def test_the_default_tuning_is_the_one_of_the_drone():
    assert Tuning() == Tuning(
        AxisTuning(1.44, 19.6, 0.0159, 200),
        AxisTuning(1.51, 20.5, 0.018, 200),
        AxisTuning(1.44, 19.6, 0, 200),
    )


def test_the_tuning_comes_back_as_written_despite_float32():
    tuning = Tuning()
    payload = CONFIG[:9] + struct.pack("<" + "fffH" * 3, *tuning.values)
    config = decode(Frame(MessageType.CONFIG, payload))

    assert isinstance(config, Config)
    assert config.tuning == tuning


@pytest.mark.parametrize(
    ("name", "valid"),
    [
        ("set_tuning", True),
        ("set_tuning_p_11", False),
        ("set_tuning_d_nan", False),
        ("set_tuning_rate_2001", False),
    ],
)
def test_the_tuning_vectors_are_checked_like_the_firmware(name: str, valid: bool):
    frame = _frame(name)
    # Stessi byte e stessi controlli anche dentro un CONFIG.
    config = decode(Frame(MessageType.CONFIG, CONFIG[:9] + frame.payload))

    assert frame.type == MessageType.SET_TUNING
    assert (config is not None) is valid


def test_the_default_channel_map_is_aetr_with_arm_on_ch5_and_record_on_ch6():
    assert ChannelMap() == ChannelMap(roll=0, pitch=1, throttle=2, yaw=3, arm=4, record=5)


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


@pytest.mark.parametrize(
    ("name", "payload"),
    [("set_motor_direction_4", bytes([4, 1])), ("set_motor_direction_reversed_2", bytes([1, 2]))],
)
def test_the_invalid_motor_direction_vectors_have_the_command_layout(name: str, payload: bytes):
    # Il drone li deve scartare; qui si controlla solo che i frame siano quelli giusti.
    assert _frame(name) == Frame(MessageType.SET_MOTOR_DIRECTION, payload)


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
