from app.core.schemas.link_schema import (
    AlignmentRead,
    AxisTuningRead,
    ChannelMapRead,
    DeadbandRead,
    DroneChannelMapRead,
    DroneTuningRead,
    FirmwareRead,
    LinkRead,
    MotorDirectionRead,
    StreamsRead,
    TuningRead,
)
from app.core.services.link_service import Deadband, LinkState, MotorDirection, Streams
from app.protocol.messages import AxisTuning, ChannelMap, Config, Tuning


def to_link_read(state: LinkState) -> LinkRead:
    firmware = None

    if state.info is not None:
        firmware = FirmwareRead(protocol_version=state.info.version, name=state.info.firmware)

    return LinkRead(mode=state.mode.value, port=state.port, firmware=firmware, error=state.error)


def to_streams_read(streams: Streams) -> StreamsRead:
    return StreamsRead(imu_hz=streams.imu_hz, rc_hz=streams.rc_hz)


def to_alignment_read(config: Config | None) -> AlignmentRead:
    return AlignmentRead(alignment=None if config is None else config.alignment)


def to_deadband_read(deadband: Config | Deadband | None) -> DeadbandRead:
    """Dal CONFIG del drone (GET) o dai valori appena mandati (PUT)."""
    if deadband is None:
        return DeadbandRead(deadband=None, yaw_deadband=None)

    return DeadbandRead(deadband=deadband.deadband, yaw_deadband=deadband.yaw_deadband)


def to_channel_map_read(channel_map: ChannelMap) -> ChannelMapRead:
    return ChannelMapRead(
        roll=channel_map.roll,
        pitch=channel_map.pitch,
        throttle=channel_map.throttle,
        yaw=channel_map.yaw,
        arm=channel_map.arm,
        record=channel_map.record,
    )


def to_drone_channel_map_read(config: Config | None) -> DroneChannelMapRead:
    channel_map = None if config is None else to_channel_map_read(config.channel_map)
    return DroneChannelMapRead(channel_map=channel_map)


def to_tuning_read(tuning: Tuning) -> TuningRead:
    return TuningRead(
        roll=_to_axis_tuning_read(tuning.roll),
        pitch=_to_axis_tuning_read(tuning.pitch),
        yaw=_to_axis_tuning_read(tuning.yaw),
    )


def to_drone_tuning_read(config: Config | None) -> DroneTuningRead:
    return DroneTuningRead(tuning=None if config is None else to_tuning_read(config.tuning))


def to_motor_direction_read(direction: MotorDirection) -> MotorDirectionRead:
    return MotorDirectionRead(motor=direction.motor, reversed=direction.reversed)


def _to_axis_tuning_read(axis: AxisTuning) -> AxisTuningRead:
    return AxisTuningRead(p=axis.p, i=axis.i, d=axis.d, rate=axis.rate)
