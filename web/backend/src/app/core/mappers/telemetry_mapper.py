from typing import Literal

from app.core.mappers.link_mapper import to_channel_map_read, to_link_read, to_tuning_read
from app.core.schemas.telemetry_schema import (
    BatteryEvent,
    BlackboxDownloadEvent,
    BlackboxStatusEvent,
    ConfigEvent,
    ImuEvent,
    LogEvent,
    RcEvent,
    StatusEvent,
    TelemetryEvent,
    Vector3,
)
from app.core.services.blackbox_service import BlackboxDownload
from app.core.services.link_service import LinkEvent, LinkState
from app.protocol.frame import TextLine
from app.protocol.messages import (
    Battery,
    BlackboxData,
    BlackboxStatus,
    Config,
    Imu,
    Info,
    Log,
    LogLevel,
    Rc,
    Status,
)

_LEVELS: dict[LogLevel, Literal["debug", "info", "warning", "error"]] = {
    LogLevel.DEBUG: "debug",
    LogLevel.INFO: "info",
    LogLevel.WARNING: "warning",
    LogLevel.ERROR: "error",
}


def to_telemetry_event(event: LinkEvent) -> TelemetryEvent | None:
    """None per gli eventi che il browser non vede: INFO arriva già dentro lo stato, i
    campioni della registrazione su GET /api/blackbox."""
    match event:
        case LinkState():
            return to_link_read(event)

        case Imu(time_us, accel, gyro):
            return ImuEvent(time_us=time_us, accel=_vector(accel), gyro=_vector(gyro))

        case Rc(time_us, channels, frames_per_second):
            return RcEvent(
                time_us=time_us, channels=list(channels), frames_per_second=frames_per_second
            )

        case Status(imu_reads, imu_errors, loop_max_us, uptime_ms):
            return StatusEvent(
                imu_reads=imu_reads,
                imu_errors=imu_errors,
                loop_max_us=loop_max_us,
                uptime_ms=uptime_ms,
            )

        case Battery(voltage_mv, pin_mv):
            return BatteryEvent(voltage_mv=voltage_mv, pin_mv=pin_mv)

        case Log(level, text):
            return LogEvent(level=_LEVELS[level], text=text, source="frame")

        case TextLine(text):
            return LogEvent(level="info", text=text, source="text")

        case Config(alignment, deadband, yaw_deadband, channel_map, tuning):
            return ConfigEvent(
                alignment=alignment,
                deadband=deadband,
                yaw_deadband=yaw_deadband,
                channel_map=to_channel_map_read(channel_map),
                tuning=to_tuning_read(tuning),
            )

        case BlackboxStatus(record_id, samples, capacity, rate_hz, recording):
            return BlackboxStatusEvent(
                id=record_id,
                samples=samples,
                capacity=capacity,
                rate_hz=rate_hz,
                recording=recording,
            )

        case BlackboxDownload(record_id, received, total):
            return BlackboxDownloadEvent(id=record_id, received=received, total=total)

        case Info() | BlackboxData():
            return None


def _vector(values: tuple[float, float, float]) -> Vector3:
    x, y, z = values
    return Vector3(x=x, y=y, z=z)
