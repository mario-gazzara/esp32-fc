from fastapi import APIRouter

from app.core.deps import LinkServiceDep
from app.core.mappers.link_mapper import (
    to_alignment_read,
    to_channel_map_read,
    to_deadband_read,
    to_drone_channel_map_read,
    to_link_read,
    to_streams_read,
)
from app.core.schemas.link_schema import (
    AlignmentRead,
    AlignmentWrite,
    ChannelMapRead,
    ChannelMapWrite,
    DeadbandRead,
    DeadbandWrite,
    DroneChannelMapRead,
    LinkConnect,
    LinkRead,
    StreamsRead,
    StreamsWrite,
)
from app.core.services.link_service import ChannelMap, Deadband, Streams

router = APIRouter(prefix="/link", tags=["link"])


@router.get("")
async def get_link(link: LinkServiceDep) -> LinkRead:
    return to_link_read(link.state)


@router.post("")
async def connect(body: LinkConnect, link: LinkServiceDep) -> LinkRead:
    return to_link_read(await link.connect(body.port))


@router.delete("")
async def disconnect(link: LinkServiceDep) -> LinkRead:
    return to_link_read(await link.disconnect())


@router.get("/streams")
async def get_streams(link: LinkServiceDep) -> StreamsRead:
    return to_streams_read(link.streams)


@router.put("/streams")
async def set_streams(body: StreamsWrite, link: LinkServiceDep) -> StreamsRead:
    streams = await link.set_streams(Streams(imu_hz=body.imu_hz, rc_hz=body.rc_hz))
    return to_streams_read(streams)


@router.get("/alignment")
async def get_alignment(link: LinkServiceDep) -> AlignmentRead:
    return to_alignment_read(link.config)


@router.put("/alignment")
async def set_alignment(body: AlignmentWrite, link: LinkServiceDep) -> AlignmentRead:
    """Il drone lo applica e lo salva in flash; la conferma arriva sul WebSocket (config)."""
    return AlignmentRead(alignment=await link.set_alignment(body.alignment))


@router.get("/deadband")
async def get_deadband(link: LinkServiceDep) -> DeadbandRead:
    return to_deadband_read(link.config)


@router.put("/deadband")
async def set_deadband(body: DeadbandWrite, link: LinkServiceDep) -> DeadbandRead:
    """Il drone la applica e la salva in flash; la conferma arriva sul WebSocket (config)."""
    deadband = Deadband(deadband=body.deadband, yaw_deadband=body.yaw_deadband)
    return to_deadband_read(await link.set_deadband(deadband))


@router.get("/channel-map")
async def get_channel_map(link: LinkServiceDep) -> DroneChannelMapRead:
    return to_drone_channel_map_read(link.config)


@router.put("/channel-map")
async def set_channel_map(body: ChannelMapWrite, link: LinkServiceDep) -> ChannelMapRead:
    """Il drone la applica e la salva in flash; la conferma arriva sul WebSocket (config)."""
    channel_map = ChannelMap(
        roll=body.roll, pitch=body.pitch, throttle=body.throttle, yaw=body.yaw, arm=body.arm
    )
    return to_channel_map_read(await link.set_channel_map(channel_map))
