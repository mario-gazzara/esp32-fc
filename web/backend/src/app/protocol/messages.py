"""I messaggi del protocollo v1: da frame a dati e da dati a frame.

Stessi campi e stesse lunghezze di lib/fc_protocol/src/fc_protocol.h nel
firmware. Numeri little-endian, float a 32 bit, testi UTF-8.
"""

import struct
from dataclasses import dataclass, field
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

# Motori del drone (M1-M4 = 0-3), vedi encode_set_motor_direction.
MOTORS = 4

# Limiti della taratura, vedi AxisTuning.
MAX_P = 10.0
MAX_I = 100.0
MAX_D = 0.2
MAX_RATE = 2000

# Campioni della registrazione in un frame BLACKBOX_DATA, e le scale degli interi:
# velocità in decimi di °/s, termini del PID e motori in decimillesimi.
BLACKBOX_SAMPLES_PER_FRAME = 5
BLACKBOX_RATE_SCALE = 10.0
BLACKBOX_TERM_SCALE = 10000.0


class MessageType(IntEnum):
    """Il bit alto dice la direzione: 0x0_ dal PC al drone, 0x8_ dal drone al PC."""

    HELLO = 0x01
    SET_STREAMS = 0x02
    SET_ALIGNMENT = 0x03
    SET_DEADBAND = 0x04
    SET_CHANNEL_MAP = 0x05
    SET_MOTOR_DIRECTION = 0x06
    SET_TUNING = 0x07
    BLACKBOX_READ = 0x08
    CALIBRATE_GYRO = 0x09
    INFO = 0x81
    IMU = 0x82
    RC = 0x83
    STATUS = 0x84
    LOG = 0x85
    CONFIG = 0x86
    BATTERY = 0x87
    BLACKBOX_STATUS = 0x88
    BLACKBOX_DATA = 0x89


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

    I valori di partenza sono quelli del drone: AETR, arm su CH5, registrazione su CH6.
    """

    roll: int = 0
    pitch: int = 1
    throttle: int = 2
    yaw: int = 3
    arm: int = 4
    record: int = 5

    @property
    def channels(self) -> tuple[int, int, int, int, int, int]:
        return (self.roll, self.pitch, self.throttle, self.yaw, self.arm, self.record)

    def is_valid(self) -> bool:
        """Come nel firmware: canali che esistono, e due comandi mai sullo stesso."""
        channels = self.channels
        return all(0 <= c < CHANNELS for c in channels) and len(set(channels)) == len(channels)


@dataclass(frozen=True, slots=True)
class AxisTuning:
    """La taratura di un asse. P, I e D in millesimi di motore, tempo in secondi."""

    p: float  # per °/s di errore, 0-MAX_P
    i: float  # per ° di errore accumulato, 0-MAX_I
    d: float  # per °/s² di accelerazione angolare, 0-MAX_D
    rate: int  # °/s con lo stick tutto da una parte, 0-MAX_RATE

    @property
    def values(self) -> tuple[float, float, float, int]:
        return (self.p, self.i, self.d, self.rate)

    def is_valid(self) -> bool:
        # Come nel firmware: un NaN non passa nessun confronto.
        gains = ((self.p, MAX_P), (self.i, MAX_I), (self.d, MAX_D))
        return all(0 <= gain <= top for gain, top in gains) and 0 <= self.rate <= MAX_RATE


@dataclass(frozen=True, slots=True)
class Tuning:
    """PID e rate di ogni asse. I valori di partenza sono quelli del drone."""

    roll: AxisTuning = field(default_factory=lambda: AxisTuning(1.44, 19.6, 0.0159, 200))
    pitch: AxisTuning = field(default_factory=lambda: AxisTuning(1.51, 20.5, 0.018, 200))
    yaw: AxisTuning = field(default_factory=lambda: AxisTuning(1.44, 19.6, 0.0, 200))

    @property
    def values(self) -> tuple[float, ...]:
        """Nell'ordine del frame: roll, pitch, yaw, ognuno P, I, D e rate."""
        return (*self.roll.values, *self.pitch.values, *self.yaw.values)

    def is_valid(self) -> bool:
        return all(axis.is_valid() for axis in (self.roll, self.pitch, self.yaw))


@dataclass(frozen=True, slots=True)
class Config:
    """Le impostazioni salvate nel drone, mandate dopo ogni INFO e a ogni cambio.

    alignment, 0-7, dice come è montato il chip dell'IMU: i bit 0-1 dove punta
    la sua freccia X rispetto al muso (0 avanti, 1 destra, 2 dietro, 3 sinistra),
    il bit 2 se è capovolto.

    deadband (roll e pitch) e yaw_deadband, 0-100: di quanto si può muovere lo
    stick attorno al centro senza che il drone reagisca.

    channel_map dice da quale canale della radio prendere ogni comando.

    tuning: PID e rate di ogni asse.
    """

    alignment: int
    deadband: int
    yaw_deadband: int
    channel_map: ChannelMap
    tuning: Tuning = field(default_factory=Tuning)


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


@dataclass(frozen=True, slots=True)
class BlackboxStatus:
    """La registrazione in volo nella RAM del drone, mandata ogni secondo.

    id cambia a ogni registrazione (0 = ancora nessuna); samples quanti campioni ha,
    capacity quanti ce ne stanno, rate_hz quanti al secondo.
    """

    id: int
    samples: int
    capacity: int
    rate_hz: int
    recording: bool


@dataclass(frozen=True, slots=True)
class BlackboxRead:
    """Chiede al drone count campioni della registrazione id, dal campione first."""

    id: int
    first: int
    count: int


@dataclass(frozen=True, slots=True)
class BlackboxAxis:
    """Un asse in un campione: velocità chiesta e misurata in °/s, termini del PID
    in frazione di motore (la loro somma, tagliata a ±0.5, va al mixer)."""

    setpoint: float
    gyro: float
    p: float
    i: float
    d: float


@dataclass(frozen=True, slots=True)
class BlackboxSample:
    """Un giro di controllo: micros() del drone, i tre assi e il gas mandato ai
    motori (0-1, con il minimo da armato)."""

    time_us: int
    roll: BlackboxAxis
    pitch: BlackboxAxis
    yaw: BlackboxAxis
    motors: tuple[float, float, float, float]


@dataclass(frozen=True, slots=True)
class BlackboxData:
    """Campioni della registrazione id, a partire dal numero first."""

    id: int
    first: int
    samples: tuple[BlackboxSample, ...]


type Message = Info | Imu | Rc | Status | Log | Config | Battery | BlackboxStatus | BlackboxData

_IMU = struct.Struct("<I6f")
_RC = struct.Struct(f"<I{CHANNELS}HH")
_STATUS = struct.Struct("<HHHI")
_SET_STREAMS = struct.Struct("<HH")
_BATTERY = struct.Struct("<HH")
_TUNING = struct.Struct("<" + "fffH" * 3)
_CONFIG = struct.Struct("<9B" + _TUNING.format.removeprefix("<"))
_SET_DEADBAND = struct.Struct("<BB")
_SET_CHANNEL_MAP = struct.Struct("<6B")
_SET_MOTOR_DIRECTION = struct.Struct("<BB")
_BLACKBOX_STATUS = struct.Struct("<4HB")
_BLACKBOX_READ = struct.Struct("<3H")
_BLACKBOX_DATA_HEADER = struct.Struct("<HHB")
# Tempo, poi per roll, pitch e yaw setpoint, gyro, P, I e D, poi i 4 motori.
_BLACKBOX_SAMPLE = struct.Struct(f"<I15h{MOTORS}H")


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
            alignment, deadband, yaw_deadband, *rest = _CONFIG.unpack(payload)
            channel_map = ChannelMap(*rest[:6])
            return _config(alignment, deadband, yaw_deadband, channel_map, _tuning(rest[6:]))

        case MessageType.BATTERY if len(payload) == _BATTERY.size:
            return Battery(*_BATTERY.unpack(payload))

        case MessageType.BLACKBOX_STATUS if len(payload) == _BLACKBOX_STATUS.size:
            record_id, samples, capacity, rate_hz, recording = _BLACKBOX_STATUS.unpack(payload)
            return BlackboxStatus(record_id, samples, capacity, rate_hz, recording != 0)

        case MessageType.BLACKBOX_DATA if len(payload) >= _BLACKBOX_DATA_HEADER.size:
            return _blackbox_data(payload)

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


def encode_set_motor_direction(motor: int, reversed_: bool) -> bytes:
    """Verso di un motore (0-3 = M1-M4): il drone lo salva nell'ESC, solo da disarmato."""
    payload = _SET_MOTOR_DIRECTION.pack(motor, int(reversed_))
    return encode_frame(MessageType.SET_MOTOR_DIRECTION, payload)


def encode_set_tuning(tuning: Tuning) -> bytes:
    """PID e rate di ogni asse: il drone li usa subito e li salva in flash."""
    return encode_frame(MessageType.SET_TUNING, _TUNING.pack(*tuning.values))


def encode_calibrate_gyro() -> bytes:
    """Rifà lo zero del gyro: 2 s con il drone fermo, solo da disarmato. L'esito
    arriva come LOG del drone."""
    return encode_frame(MessageType.CALIBRATE_GYRO, b"")


def encode_blackbox_read(read: BlackboxRead) -> bytes:
    """Campioni della registrazione: il drone risponde con frame BLACKBOX_DATA, solo
    da disarmato e se id è la registrazione che ha."""
    return encode_frame(
        MessageType.BLACKBOX_READ, _BLACKBOX_READ.pack(read.id, read.first, read.count)
    )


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
        message.alignment,
        message.deadband,
        message.yaw_deadband,
        *message.channel_map.channels,
        *message.tuning.values,
    )
    return encode_frame(MessageType.CONFIG, payload)


def encode_battery(message: Battery) -> bytes:
    """Frame del drone: serve ai test e a simulare il drone senza scheda."""
    return encode_frame(MessageType.BATTERY, _BATTERY.pack(message.voltage_mv, message.pin_mv))


def encode_blackbox_status(message: BlackboxStatus) -> bytes:
    """Frame del drone: serve ai test e a simulare il drone senza scheda."""
    payload = _BLACKBOX_STATUS.pack(
        message.id, message.samples, message.capacity, message.rate_hz, int(message.recording)
    )
    return encode_frame(MessageType.BLACKBOX_STATUS, payload)


def encode_blackbox_data(message: BlackboxData) -> bytes:
    """Frame del drone: serve ai test e a simulare il drone senza scheda. Come nel
    firmware, i valori fuori scala restano al limite."""
    header = _BLACKBOX_DATA_HEADER.pack(message.id, message.first, len(message.samples))
    samples = b"".join(_pack_blackbox_sample(sample) for sample in message.samples)
    return encode_frame(MessageType.BLACKBOX_DATA, header + samples)


def _text(data: bytes) -> str:
    # Un byte rovinato non deve far perdere tutto il messaggio.
    return data.decode("utf-8", errors="replace")


def _tuning(values: list[float]) -> Tuning:
    return Tuning(*(_axis_tuning(*values[start : start + 4]) for start in (0, 4, 8)))


def _axis_tuning(p: float, i: float, d: float, rate: float) -> AxisTuning:
    return AxisTuning(_f32(p), _f32(i), _f32(d), int(rate))


def _f32(value: float) -> float:
    # 1.44 in float32 torna come 1.440000057220459: con 7 cifre si rilegge 1.44.
    return float(f"{value:.7g}")


def _config(
    alignment: int, deadband: int, yaw_deadband: int, channel_map: ChannelMap, tuning: Tuning
) -> Config | None:
    # Un CONFIG con un valore impossibile si scarta tutto, come gli altri frame rovinati.
    if (
        alignment >= ALIGNMENT_COUNT
        or max(deadband, yaw_deadband) > MAX_DEADBAND
        or not channel_map.is_valid()
        or not tuning.is_valid()
    ):
        return None

    return Config(alignment, deadband, yaw_deadband, channel_map, tuning)


def _blackbox_data(payload: bytes) -> BlackboxData | None:
    record_id, first, count = _BLACKBOX_DATA_HEADER.unpack_from(payload)
    body = payload[_BLACKBOX_DATA_HEADER.size :]

    if count > BLACKBOX_SAMPLES_PER_FRAME or len(body) != count * _BLACKBOX_SAMPLE.size:
        return None

    samples = tuple(
        _unpack_blackbox_sample(values) for values in _BLACKBOX_SAMPLE.iter_unpack(body)
    )
    return BlackboxData(record_id, first, samples)


def _unpack_blackbox_sample(values: tuple[int, ...]) -> BlackboxSample:
    time_us, *rest = values
    axes = [_blackbox_axis(rest[offset : offset + 5]) for offset in (0, 5, 10)]
    m1, m2, m3, m4 = (motor / BLACKBOX_TERM_SCALE for motor in rest[15:])
    return BlackboxSample(time_us, axes[0], axes[1], axes[2], (m1, m2, m3, m4))


def _blackbox_axis(values: list[int]) -> BlackboxAxis:
    setpoint, gyro, p, i, d = values
    return BlackboxAxis(
        setpoint / BLACKBOX_RATE_SCALE,
        gyro / BLACKBOX_RATE_SCALE,
        p / BLACKBOX_TERM_SCALE,
        i / BLACKBOX_TERM_SCALE,
        d / BLACKBOX_TERM_SCALE,
    )


def _pack_blackbox_sample(sample: BlackboxSample) -> bytes:
    axes: list[int] = []
    for axis in (sample.roll, sample.pitch, sample.yaw):
        axes += [_fixed(axis.setpoint, BLACKBOX_RATE_SCALE), _fixed(axis.gyro, BLACKBOX_RATE_SCALE)]
        axes += [_fixed(term, BLACKBOX_TERM_SCALE) for term in (axis.p, axis.i, axis.d)]

    motors = [_fixed(motor, BLACKBOX_TERM_SCALE, 0, 65535) for motor in sample.motors]
    return _BLACKBOX_SAMPLE.pack(sample.time_us, *axes, *motors)


def _fixed(value: float, scale: float, low: int = -32768, high: int = 32767) -> int:
    return max(low, min(high, round(value * scale)))


def _utf8(text: str, max_bytes: int) -> bytes:
    # Come nel firmware: si taglia senza spezzare un carattere a metà.
    return text.encode("utf-8")[:max_bytes].decode("utf-8", errors="ignore").encode("utf-8")
