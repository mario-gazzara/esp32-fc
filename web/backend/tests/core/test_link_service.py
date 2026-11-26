# pyright: standard
import asyncio
from collections.abc import AsyncIterator

import pytest

from app.core.services.blackbox_service import BlackboxDownload, BlackboxService
from app.core.services.link_service import (
    Deadband,
    LinkError,
    LinkEvent,
    LinkMode,
    LinkService,
    LinkState,
    MotorDirection,
    Streams,
)
from app.protocol.frame import TextLine
from app.protocol.messages import (
    AxisTuning,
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
    Tuning,
    encode_blackbox_data,
    encode_blackbox_read,
    encode_blackbox_status,
    encode_calibrate_gyro,
    encode_config,
    encode_hello,
    encode_imu,
    encode_info,
    encode_log,
    encode_set_alignment,
    encode_set_channel_map,
    encode_set_deadband,
    encode_set_motor_direction,
    encode_set_streams,
    encode_set_tuning,
)
from tests.conftest import TEST_BAUDRATE
from tests.fake_drone import FakeDrone

IMU = Imu(1000, (0.0, 0.0, 1.0), (0.5, -0.5, 0.0))

# Valori che restano uguali dopo il passaggio agli interi del frame.
BLACKBOX_SAMPLES = tuple(
    BlackboxSample(
        1000 * n,
        BlackboxAxis(n / 10, -n / 10, n / 10000, 0.0, 0.0),
        BlackboxAxis(0.0, 0.0, 0.0, 0.0, 0.0),
        BlackboxAxis(0.0, 0.0, 0.0, 0.0, 0.0),
        (0.1, 0.2, 0.3, 0.4),
    )
    for n in range(12)
)


def _blackbox(window: int = 250, timeout_s: float = 0.5) -> BlackboxService:
    return BlackboxService(window=window, timeout_s=timeout_s)


@pytest.fixture
async def link() -> AsyncIterator[LinkService]:
    service = LinkService(
        TEST_BAUDRATE, hello_interval_s=0.05, silence_timeout_s=0.3, blackbox=_blackbox()
    )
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
    link = LinkService(921600, hello_interval_s=0.05, silence_timeout_s=0.3, blackbox=_blackbox())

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


# Due testi di lunghezza diversa: i byte si leggono a due a due, e l'ultimo
# può restare da solo prima della chiusura.
@pytest.mark.parametrize("text", ["ciao", "ciao!"])
async def test_the_last_message_before_the_drone_closes_on_wifi_arrives(link, text: str):
    goodbye = encode_info(1, "esp32-fc") + encode_log(Log(LogLevel.WARNING, text))

    async def say_goodbye(_: asyncio.StreamReader, writer: asyncio.StreamWriter) -> None:
        writer.write(goodbye)
        await writer.drain()
        writer.close()

    server = await asyncio.start_server(say_goodbye, "127.0.0.1", 0)
    port = server.sockets[0].getsockname()[1]

    async with server, link.subscribe() as events:
        await link.connect(f"socket://127.0.0.1:{port}")

        assert await next_matching(events, Log) == Log(LogLevel.WARNING, text)


async def test_a_slow_subscriber_loses_events_but_blocks_nobody(drone: FakeDrone):
    link = LinkService(
        TEST_BAUDRATE,
        hello_interval_s=0.05,
        silence_timeout_s=0.3,
        blackbox=_blackbox(),
        queue_size=2,
    )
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


async def test_tuning_needs_the_drone_in_binary(link, drone: FakeDrone):
    await link.connect(drone.port)

    with pytest.raises(LinkError):
        await link.set_tuning(Tuning())


async def test_tuning_is_sent_and_the_config_is_published(link, drone: FakeDrone):
    tuning = Tuning(
        AxisTuning(1.44, 19.6, 0.0159, 670),
        AxisTuning(1.51, 20.5, 0.018, 600),
        AxisTuning(1.44, 19.6, 0, 400),
    )

    async with link.subscribe() as events:
        await link.connect(drone.port)
        drone.send(encode_info(1, "esp32-fc"))
        await wait_for_mode(link, LinkMode.BINARY)

        assert await link.set_tuning(tuning) == tuning
        await drone.wait_for(encode_set_tuning(tuning))

        drone.send(encode_config(Config(3, 5, 10, ChannelMap(), tuning)))
        assert await next_matching(events, Config) == Config(3, 5, 10, ChannelMap(), tuning)
        assert link.config == Config(3, 5, 10, ChannelMap(), tuning)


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


async def test_motor_direction_needs_the_drone_in_binary(link, drone: FakeDrone):
    await link.connect(drone.port)

    with pytest.raises(LinkError):
        await link.set_motor_direction(MotorDirection(1, True))


async def test_motor_direction_is_sent(link, drone: FakeDrone):
    await link.connect(drone.port)
    drone.send(encode_info(1, "esp32-fc"))
    await wait_for_mode(link, LinkMode.BINARY)

    assert await link.set_motor_direction(MotorDirection(1, True)) == MotorDirection(1, True)
    await drone.wait_for(encode_set_motor_direction(1, True))


async def test_gyro_calibration_needs_the_drone_in_binary(link, drone: FakeDrone):
    await link.connect(drone.port)

    with pytest.raises(LinkError):
        await link.calibrate_gyro()


async def test_gyro_calibration_is_sent(link, drone: FakeDrone):
    await link.connect(drone.port)
    drone.send(encode_info(1, "esp32-fc"))
    await wait_for_mode(link, LinkMode.BINARY)

    await link.calibrate_gyro()
    await drone.wait_for(encode_calibrate_gyro())


def _blackbox_frames(record_id: int, first: int, last: int) -> bytes:
    """I campioni da first a last come li manda il drone: al massimo 5 per frame."""
    return b"".join(
        encode_blackbox_data(
            BlackboxData(record_id, start, BLACKBOX_SAMPLES[start : min(start + 5, last)])
        )
        for start in range(first, last, 5)
    )


async def test_a_stopped_recording_is_downloaded_in_windows(drone: FakeDrone):
    blackbox = _blackbox(window=7)
    link = LinkService(
        TEST_BAUDRATE, hello_interval_s=0.05, silence_timeout_s=0.3, blackbox=blackbox
    )
    status = encode_blackbox_status(BlackboxStatus(42, 12, 100, 1000, recording=False))

    try:
        async with link.subscribe() as events:
            await link.connect(drone.port)
            drone.send(encode_info(1, "esp32-fc") + status * 2)

            await drone.wait_for(encode_blackbox_read(BlackboxRead(42, 0, 7)))
            drone.send(_blackbox_frames(42, 0, 7))
            await drone.wait_for(encode_blackbox_read(BlackboxRead(42, 7, 5)))
            drone.send(_blackbox_frames(42, 7, 12))

            async with asyncio.timeout(1.0):
                while blackbox.recording is None:
                    await asyncio.sleep(0.01)

            assert blackbox.recording.samples == BLACKBOX_SAMPLES
            published = _drain(events)
            assert [e for e in published if isinstance(e, BlackboxDownload)] == [
                BlackboxDownload(42, 0, 12),
                BlackboxDownload(42, 7, 12),
                BlackboxDownload(42, 12, 12),
            ]
            # Lo stato arriva ogni secondo: passa avanti solo quando cambia.
            assert [e for e in published if isinstance(e, BlackboxStatus)] == [
                BlackboxStatus(42, 12, 100, 1000, recording=False)
            ]
            assert not any(isinstance(e, BlackboxData) for e in published)
    finally:
        await link.disconnect()


async def test_a_window_without_answer_is_asked_again(drone: FakeDrone):
    link = LinkService(
        TEST_BAUDRATE,
        hello_interval_s=0.05,
        silence_timeout_s=0.3,
        blackbox=_blackbox(window=7, timeout_s=0.1),
    )
    read = encode_blackbox_read(BlackboxRead(42, 0, 7))

    try:
        await link.connect(drone.port)
        drone.send(
            encode_info(1, "esp32-fc")
            + encode_blackbox_status(BlackboxStatus(42, 12, 100, 1000, recording=False))
        )

        # Tra le due passano gli HELLO: si contano, non si cercano attaccate.
        async with asyncio.timeout(1.0):
            while drone.received().count(read) < 2:
                await asyncio.sleep(0.01)
    finally:
        await link.disconnect()
