"""I messaggi del protocollo v1: da frame a dati e da dati a frame.

Stessi campi e stesse lunghezze di lib/fc_protocol/src/fc_protocol.h nel
firmware. Numeri little-endian, float a 32 bit, testi UTF-8.
"""

import struct
from dataclasses import dataclass
from enum import IntEnum

from app.protocol.frame import MAX_PAYLOAD, Frame, encode_frame

VERSION = 1

CHANNELS = 16

# Oltre queste frequenze il firmware limita quello che chiediamo.
MAX_IMU_HZ = 1000
MAX_RC_HZ = 100

# Allineamenti dell'IMU possibili (0-7), vedi Config.
ALIGNMENT_COUNT = 8

# Deadband massima degli stick (0-100), vedi Config.
MAX_DEADBAND = 100


class MessageType(IntEnum):
    """Il bit alto dice la direzione: 0x0_ dal PC al drone, 0x8_ dal drone al PC."""

    HELLO = 0x01
    SET_STREAMS = 0x02
    SET_ALIGNMENT = 0x03
    SET_DEADBAND = 0x04
    SET_CHANNEL_MAP = 0x05
    INFO = 0x81
    IMU = 0x82
    RC = 0x83
    STATUS = 0x84
    LOG = 0x85
    CONFIG = 0x86
    BATTERY = 0x87


class LogLevel(IntEnum):
    DEBUG = 0
    INFO = 1
    WARNING = 2
    ERROR = 3


@dataclass(frozen=True, slots=True)
class Info:
    """Risposta del drone a HELLO."""

    version: int
    firmware: str


@dataclass(frozen=True, slots=True)
class Imu:
    """Accelerometro in g, giroscopio in °/s (offset della calibrazione già tolto)."""

    time_us: int
    accel: tuple[float, float, float]
    gyro: tuple[float, float, float]


@dataclass(frozen=True, slots=True)
class Rc:
    """Canali grezzi della radio (172-1811, 0 = mai ricevuto) e frame CRSF al secondo."""

    time_us: int
    channels: tuple[int, ...]
    frames_per_second: int


@dataclass(frozen=True, slots=True)
class Status:
    """Statistiche dell'ultimo secondo, mandate una volta al secondo."""

    imu_reads: int
    imu_errors: int
    loop_max_us: int
    uptime_ms: int


@dataclass(frozen=True, slots=True)
class ChannelMap:
    """Su quale canale della radio arriva ogni comando: 0-15, 0 = CH1.

    I valori di partenza sono quelli del drone: AETR, arm su CH5.
    """

    roll: int = 0
    pitch: int = 1
    throttle: int = 2
    yaw: int = 3
    arm: int = 4

    @property
    def channels(self) -> tuple[int, int, int, int, int]:
        return (self.roll, self.pitch, self.throttle, self.yaw, self.arm)

    def is_valid(self) -> bool:
        """Come nel firmware: canali che esistono, e due comandi mai sullo stesso."""
        channels = self.channels
        return all(0 <= c < CHANNELS for c in channels) and len(set(channels)) == len(channels)


@dataclass(frozen=True, slots=True)
class Config:
    """Le impostazioni salvate nel drone, mandate dopo ogni INFO e a ogni cambio.

    alignment, 0-7, dice come è montato il chip dell'IMU: i bit 0-1 dove punta
    la sua freccia X rispetto al muso (0 avanti, 1 destra, 2 dietro, 3 sinistra),
    il bit 2 se è capovolto.

    deadband (roll e pitch) e yaw_deadband, 0-100: di quanto si può muovere lo
    stick attorno al centro senza che il drone reagisca.

    channel_map dice da quale canale della radio prendere ogni comando.
    """

    alignment: int
    deadband: int
    yaw_deadband: int
    channel_map: ChannelMap


@dataclass(frozen=True, slots=True)
class Battery:
    """Tensione della batteria (filtrata) e sul pin dell'ADC, in millivolt.

    Quella sul pin serve a calibrare il partitore: tensione vera della batteria
    (misurata col tester) diviso tensione sul pin.
    """

    voltage_mv: int
    pin_mv: int


@dataclass(frozen=True, slots=True)
class Log:
    level: LogLevel
    text: str


type Message = Info | Imu | Rc | Status | Log | Config | Battery

_IMU = struct.Struct("<I6f")
_RC = struct.Struct(f"<I{CHANNELS}HH")
_STATUS = struct.Struct("<HHHI")
_SET_STREAMS = struct.Struct("<HH")
_BATTERY = struct.Struct("<HH")
_CONFIG = struct.Struct("<8B")
_SET_DEADBAND = struct.Struct("<BB")
_SET_CHANNEL_MAP = struct.Struct("<5B")


def decode(frame: Frame) -> Message | None:
    """Il messaggio dentro un frame del drone.

    None per i tipi che non conosciamo e per i payload di lunghezza sbagliata:
    si ignorano, come fa il firmware.
    """
    payload = frame.payload

    match frame.type:
        case MessageType.INFO if len(payload) >= 1:
            return Info(payload[0], _text(payload[1:]))

        case MessageType.IMU if len(payload) == _IMU.size:
            time_us, ax, ay, az, gx, gy, gz = _IMU.unpack(payload)
            return Imu(time_us, (ax, ay, az), (gx, gy, gz))

        case MessageType.RC if len(payload) == _RC.size:
            time_us, *channels, frames_per_second = _RC.unpack(payload)
            return Rc(time_us, tuple(channels), frames_per_second)

        case MessageType.STATUS if len(payload) == _STATUS.size:
            return Status(*_STATUS.unpack(payload))

        case MessageType.LOG if len(payload) >= 1 and payload[0] in LogLevel:
            return Log(LogLevel(payload[0]), _text(payload[1:]))

        case MessageType.CONFIG if len(payload) == _CONFIG.size:
            return _config(*_CONFIG.unpack(payload))

        case MessageType.BATTERY if len(payload) == _BATTERY.size:
            return Battery(*_BATTERY.unpack(payload))

        case _:
            return None


def encode_hello(version: int = VERSION) -> bytes:
    return encode_frame(MessageType.HELLO, bytes([version]))


def encode_set_streams(imu_hz: int, rc_hz: int) -> bytes:
    """Quali dati vogliamo dal drone e ogni quanto; 0 = non mandarli."""
    return encode_frame(MessageType.SET_STREAMS, _SET_STREAMS.pack(imu_hz, rc_hz))


def encode_set_alignment(alignment: int) -> bytes:
    """Come è montata l'IMU (0-7): il drone la usa subito e la salva in flash."""
    return encode_frame(MessageType.SET_ALIGNMENT, bytes([alignment]))


def encode_set_deadband(deadband: int, yaw_deadband: int) -> bytes:
    """Deadband degli stick (0-100): il drone la usa subito e la salva in flash."""
    return encode_frame(MessageType.SET_DEADBAND, _SET_DEADBAND.pack(deadband, yaw_deadband))


def encode_set_channel_map(channel_map: ChannelMap) -> bytes:
    """Quale canale per ogni comando: il drone la usa subito e la salva in flash."""
    return encode_frame(MessageType.SET_CHANNEL_MAP, _SET_CHANNEL_MAP.pack(*channel_map.channels))


def encode_info(version: int, firmware: str) -> bytes:
    """Frame del drone: serve ai test e a simulare il drone senza scheda."""
    return encode_frame(MessageType.INFO, bytes([version]) + _utf8(firmware, MAX_PAYLOAD - 1))


def encode_imu(message: Imu) -> bytes:
    """Frame del drone: serve ai test e a simulare il drone senza scheda."""
    payload = _IMU.pack(message.time_us, *message.accel, *message.gyro)
    return encode_frame(MessageType.IMU, payload)


def encode_rc(message: Rc) -> bytes:
    """Frame del drone: serve ai test e a simulare il drone senza scheda."""
    payload = _RC.pack(message.time_us, *message.channels, message.frames_per_second)
    return encode_frame(MessageType.RC, payload)


def encode_status(message: Status) -> bytes:
    """Frame del drone: serve ai test e a simulare il drone senza scheda."""
    payload = _STATUS.pack(
        message.imu_reads, message.imu_errors, message.loop_max_us, message.uptime_ms
    )
    return encode_frame(MessageType.STATUS, payload)


def encode_log(message: Log) -> bytes:
    """Frame del drone: serve ai test e a simulare il drone senza scheda."""
    payload = bytes([message.level]) + _utf8(message.text, MAX_PAYLOAD - 1)
    return encode_frame(MessageType.LOG, payload)


def encode_config(message: Config) -> bytes:
    """Frame del drone: serve ai test e a simulare il drone senza scheda."""
    payload = _CONFIG.pack(
        message.alignment, message.deadband, message.yaw_deadband, *message.channel_map.channels
    )
    return encode_frame(MessageType.CONFIG, payload)


def encode_battery(message: Battery) -> bytes:
    """Frame del drone: serve ai test e a simulare il drone senza scheda."""
    return encode_frame(MessageType.BATTERY, _BATTERY.pack(message.voltage_mv, message.pin_mv))


def _text(data: bytes) -> str:
    # Un byte rovinato non deve far perdere tutto il messaggio.
    return data.decode("utf-8", errors="replace")


def _config(alignment: int, deadband: int, yaw_deadband: int, *channels: int) -> Config | None:
    # Un CONFIG con un valore impossibile si scarta tutto, come gli altri frame rovinati.
    channel_map = ChannelMap(*channels)

    if (
        alignment >= ALIGNMENT_COUNT
        or max(deadband, yaw_deadband) > MAX_DEADBAND
        or not channel_map.is_valid()
    ):
        return None

    return Config(alignment, deadband, yaw_deadband, channel_map)


def _utf8(text: str, max_bytes: int) -> bytes:
    # Come nel firmware: si taglia senza spezzare un carattere a metà.
    return text.encode("utf-8")[:max_bytes].decode("utf-8", errors="ignore").encode("utf-8")
