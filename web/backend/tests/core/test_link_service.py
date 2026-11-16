# pyright: standard
import asyncio
from collections.abc import AsyncIterator

import pytest

from app.core.services.link_service import (
    Deadband,
    LinkError,
    LinkEvent,
    LinkMode,
    LinkService,
    LinkState,
    Streams,
)
from app.protocol.frame import TextLine
from app.protocol.messages import (
    ChannelMap,
    Config,
    Imu,
    Info,
    Log,
    LogLevel,
    encode_config,
    encode_hello,
    encode_imu,
    encode_info,
    encode_log,
    encode_set_alignment,
    encode_set_channel_map,
    encode_set_deadband,
    encode_set_streams,
)
from tests.conftest import TEST_BAUDRATE
from tests.fake_drone import FakeDrone

IMU = Imu(1000, (0.0, 0.0, 1.0), (0.5, -0.5, 0.0))


@pytest.fixture
async def link() -> AsyncIterator[LinkService]:
    service = LinkService(TEST_BAUDRATE, hello_interval_s=0.05, silence_timeout_s=0.3)
    yield service
    await service.disconnect()


async def next_matching[T](
    queue: asyncio.Queue[LinkEvent], kind: type[T], timeout: float = 1.0
) -> T:
    async with asyncio.timeout(timeout):
        while True:
            event = await queue.get()

            if isinstance(event, kind):
                return event


async def wait_for_mode(link: LinkService, mode: LinkMode, timeout: float = 1.0) -> None:
    async with asyncio.timeout(timeout):
        while link.state.mode is not mode:
            await asyncio.sleep(0.01)


async def test_connect_opens_the_port_in_text_mode_and_sends_hello(link, drone: FakeDrone):
    state = await link.connect(drone.port)

    assert state == LinkState(LinkMode.TEXT, port=drone.port)
    await drone.wait_for(encode_hello() * 2)


async def test_text_from_the_drone_arrives_as_lines(link, drone: FakeDrone):
    async with link.subscribe() as events:
        await link.connect(drone.port)
        drone.send(b"Calibrazione giroscopio...\r\n")

        assert await next_matching(events, TextLine) == TextLine("Calibrazione giroscopio...")


async def test_info_switches_to_binary_and_sends_the_streams(link, drone: FakeDrone):
    await link.set_streams(Streams(imu_hz=100, rc_hz=50))
    await link.connect(drone.port)

    drone.send(encode_info(1, "esp32-fc"))
    await wait_for_mode(link, LinkMode.BINARY)

    assert link.state.info == Info(1, "esp32-fc")
    await drone.wait_for(encode_set_streams(100, 50))


async def test_new_streams_go_out_at_once_in_binary(link, drone: FakeDrone):
    await link.connect(drone.port)
    drone.send(encode_info(1, "esp32-fc"))
    await wait_for_mode(link, LinkMode.BINARY)

    await link.set_streams(Streams(imu_hz=500, rc_hz=0))

    await drone.wait_for(encode_set_streams(500, 0))


async def test_telemetry_reaches_every_subscriber(link, drone: FakeDrone):
    async with link.subscribe() as first, link.subscribe() as second:
        await link.connect(drone.port)
        drone.send(encode_imu(IMU) + encode_log(Log(LogLevel.WARNING, "batteria")))

        for events in (first, second):
            assert await next_matching(events, Imu) == IMU
            assert await next_matching(events, Log) == Log(LogLevel.WARNING, "batteria")


async def test_silence_in_binary_goes_back_to_text(link, drone: FakeDrone):
    await link.connect(drone.port)
    drone.send(encode_info(1, "esp32-fc"))
    await wait_for_mode(link, LinkMode.BINARY)

    await wait_for_mode(link, LinkMode.TEXT)


async def test_text_in_binary_means_the_drone_was_reset(link, drone: FakeDrone):
    await link.connect(drone.port)
    drone.send(encode_info(1, "esp32-fc"))
    await wait_for_mode(link, LinkMode.BINARY)

    drone.send(b"esp32-fc: in ascolto CRSF\n")

    await wait_for_mode(link, LinkMode.TEXT, timeout=0.2)


async def test_disconnect_closes_the_port_and_stops_hello(link, drone: FakeDrone):
    await link.connect(drone.port)
    await drone.wait_for(encode_hello())

    state = await link.disconnect()
    sent = drone.received()
    await asyncio.sleep(0.15)

    assert state == LinkState(LinkMode.CLOSED)
    assert drone.received() == sent


async def test_a_port_that_does_not_exist_is_an_error(link):
    with pytest.raises(LinkError):
        await link.connect("/dev/does-not-exist")

    assert link.state.mode is LinkMode.CLOSED


async def test_a_port_that_refuses_the_baudrate_is_an_error(drone: FakeDrone):
    # Una pty non accetta 921600 baud: come una porta che non li supporta.
    link = LinkService(921600, hello_interval_s=0.05, silence_timeout_s=0.3)

    with pytest.raises(LinkError):
        await link.connect(drone.port)

    assert link.state.mode is LinkMode.CLOSED


async def test_an_unplugged_cable_closes_the_link_with_an_error(link, drone: FakeDrone):
    await link.connect(drone.port)

    # Iscritti dopo connect: il primo evento della coda è lo stato TEXT.
    async with link.subscribe() as events:
        drone.unplug()

        while (state := await next_matching(events, LinkState)).mode is not LinkMode.CLOSED:
            pass

    assert state.error is not None


async def test_a_slow_subscriber_loses_events_but_blocks_nobody(drone: FakeDrone):
    link = LinkService(TEST_BAUDRATE, hello_interval_s=0.05, silence_timeout_s=0.3, queue_size=2)
    await link.connect(drone.port)

    async with link.subscribe() as slow, link.subscribe() as fast:
        # Un frame alla volta, come dal drone vero: il veloce li legge man mano
        # e li riceve tutti; il lento non legge mai e la sua coda resta piena
        # (lo stato iniziale più un IMU), senza fermare nessuno.
        received: list[Imu] = []

        for _ in range(5):
            drone.send(encode_imu(IMU))
            received.append(await next_matching(fast, Imu))

    await link.disconnect()

    assert received == [IMU] * 5
    assert slow.qsize() == 2


async def test_alignment_needs_the_drone_in_binary(link, drone: FakeDrone):
    await link.connect(drone.port)

    with pytest.raises(LinkError):
        await link.set_alignment(3)


async def test_alignment_is_sent_and_the_config_is_published_once(link, drone: FakeDrone):
    async with link.subscribe() as events:
        await link.connect(drone.port)
        drone.send(encode_info(1, "esp32-fc"))
        await wait_for_mode(link, LinkMode.BINARY)

        assert await link.set_alignment(3) == 3
        await drone.wait_for(encode_set_alignment(3))

        # Il drone conferma, e ripete CONFIG dopo ogni INFO: passa una volta sola.
        drone.send(encode_config(Config(3, 0, 0, ChannelMap())) * 2)
        assert await next_matching(events, Config) == Config(3, 0, 0, ChannelMap())
        assert link.config == Config(3, 0, 0, ChannelMap())

        drone.send(encode_log(Log(LogLevel.INFO, "dopo")))
        assert await next_matching(events, Log) == Log(LogLevel.INFO, "dopo")
        assert all(not isinstance(event, Config) for event in _drain(events))


async def test_deadband_needs_the_drone_in_binary(link, drone: FakeDrone):
    await link.connect(drone.port)

    with pytest.raises(LinkError):
        await link.set_deadband(Deadband(5, 10))


async def test_deadband_is_sent_and_the_config_is_published(link, drone: FakeDrone):
    async with link.subscribe() as events:
        await link.connect(drone.port)
        drone.send(encode_info(1, "esp32-fc"))
        await wait_for_mode(link, LinkMode.BINARY)

        assert await link.set_deadband(Deadband(5, 10)) == Deadband(5, 10)
        await drone.wait_for(encode_set_deadband(5, 10))

        drone.send(encode_config(Config(3, 5, 10, ChannelMap())))
        assert await next_matching(events, Config) == Config(3, 5, 10, ChannelMap())
        assert link.config == Config(3, 5, 10, ChannelMap())


async def test_channel_map_needs_the_drone_in_binary(link, drone: FakeDrone):
    await link.connect(drone.port)

    with pytest.raises(LinkError):
        await link.set_channel_map(ChannelMap())


async def test_channel_map_is_sent_and_the_config_is_published(link, drone: FakeDrone):
    taer = ChannelMap(roll=1, pitch=2, throttle=0, yaw=3, arm=4)

    async with link.subscribe() as events:
        await link.connect(drone.port)
        drone.send(encode_info(1, "esp32-fc"))
        await wait_for_mode(link, LinkMode.BINARY)

        assert await link.set_channel_map(taer) == taer
        await drone.wait_for(encode_set_channel_map(taer))

        drone.send(encode_config(Config(3, 5, 10, taer)))
        assert await next_matching(events, Config) == Config(3, 5, 10, taer)
        assert link.config == Config(3, 5, 10, taer)


async def test_a_new_subscriber_gets_the_known_config(link, drone: FakeDrone):
    await link.connect(drone.port)
    drone.send(encode_info(1, "esp32-fc") + encode_config(Config(5, 0, 0, ChannelMap())))

    async with asyncio.timeout(1):
        while link.config is None:
            await asyncio.sleep(0.01)

    async with link.subscribe() as events:
        assert isinstance(await events.get(), LinkState)
        assert await events.get() == Config(5, 0, 0, ChannelMap())


async def test_the_config_is_forgotten_on_disconnect(link, drone: FakeDrone):
    await link.connect(drone.port)
    drone.send(encode_info(1, "esp32-fc") + encode_config(Config(5, 0, 0, ChannelMap())))

    async with asyncio.timeout(1):
        while link.config is None:
            await asyncio.sleep(0.01)

    await link.disconnect()
    assert link.config is None


def _drain(queue: asyncio.Queue[LinkEvent]) -> list[LinkEvent]:
    events: list[LinkEvent] = []

    while not queue.empty():
        events.append(queue.get_nowait())

    return events
