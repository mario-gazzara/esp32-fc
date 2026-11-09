from app.core.schemas.link_schema import AlignmentRead, FirmwareRead, LinkRead, StreamsRead
from app.core.services.link_service import LinkState, Streams
from app.protocol.messages import Config


def to_link_read(state: LinkState) -> LinkRead:
    firmware = None

    if state.info is not None:
        firmware = FirmwareRead(protocol_version=state.info.version, name=state.info.firmware)

    return LinkRead(mode=state.mode.value, port=state.port, firmware=firmware, error=state.error)


def to_streams_read(streams: Streams) -> StreamsRead:
    return StreamsRead(imu_hz=streams.imu_hz, rc_hz=streams.rc_hz)


def to_alignment_read(config: Config | None) -> AlignmentRead:
    return AlignmentRead(alignment=None if config is None else config.alignment)
