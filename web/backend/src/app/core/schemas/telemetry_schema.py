"""I messaggi del WebSocket: un oggetto JSON per evento, distinto dal campo "type"."""

from typing import Annotated, Literal

from pydantic import BaseModel, Field

from app.core.schemas.link_schema import ChannelMapRead, LinkRead, TuningRead


class Vector3(BaseModel):
    x: float
    y: float
    z: float


class ImuEvent(BaseModel):
    type: Literal["imu"] = "imu"
    time_us: int
    accel: Vector3  # g
    gyro: Vector3  # °/s


class RcEvent(BaseModel):
    type: Literal["rc"] = "rc"
    time_us: int
    channels: list[int]  # grezzi CRSF: 172-1811, 0 = mai ricevuto
    frames_per_second: int


class StatusEvent(BaseModel):
    type: Literal["status"] = "status"
    imu_reads: int
    imu_errors: int
    loop_max_us: int
    uptime_ms: int


class BatteryEvent(BaseModel):
    """La tensione della batteria, una volta al secondo."""

    type: Literal["battery"] = "battery"
    voltage_mv: int  # batteria, filtrata
    pin_mv: int  # sul pin dell'ADC, per calibrare il partitore


class LogEvent(BaseModel):
    """Un messaggio del drone: frame LOG in binario, riga stampata in modalità testo."""

    type: Literal["log"] = "log"
    level: Literal["debug", "info", "warning", "error"]
    text: str
    source: Literal["frame", "text"]


class ConfigEvent(BaseModel):
    """Le impostazioni del drone: alla connessione e a ogni cambio."""

    type: Literal["config"] = "config"
    alignment: int  # 0-7, vedi AlignmentWrite
    deadband: int  # 0-100, roll e pitch
    yaw_deadband: int  # 0-100
    channel_map: ChannelMapRead
    tuning: TuningRead


class BlackboxStatusEvent(BaseModel):
    """La registrazione nella RAM del drone: a ogni cambio."""

    type: Literal["blackbox_status"] = "blackbox_status"
    id: int  # cambia a ogni registrazione, 0 = ancora nessuna
    samples: int
    capacity: int
    rate_hz: int
    recording: bool


class BlackboxDownloadEvent(BaseModel):
    """Lo scaricamento della registrazione: all'inizio, a ogni finestra e alla fine
    (received == total, la registrazione è su GET /api/blackbox)."""

    type: Literal["blackbox_download"] = "blackbox_download"
    id: int
    received: int
    total: int


type TelemetryEvent = Annotated[
    LinkRead
    | ImuEvent
    | RcEvent
    | StatusEvent
    | BatteryEvent
    | LogEvent
    | ConfigEvent
    | BlackboxStatusEvent
    | BlackboxDownloadEvent,
    Field(discriminator="type"),
]
