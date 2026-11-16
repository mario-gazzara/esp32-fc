# pyright: standard
import time
from collections.abc import Iterator
from types import SimpleNamespace
from typing import Any

import pytest
from fastapi.testclient import TestClient
from starlette.testclient import WebSocketTestSession

from app.main import create_app
from app.protocol.messages import (
    Battery,
    ChannelMap,
    Config,
    Imu,
    Log,
    LogLevel,
    encode_battery,
    encode_config,
    encode_imu,
    encode_info,
    encode_log,
    encode_set_alignment,
    encode_set_channel_map,
    encode_set_deadband,
)
from app.settings import Settings
from tests.conftest import TEST_BAUDRATE
from tests.fake_drone import FakeDrone


@pytest.fixture
def client() -> Iterator[TestClient]:
    config = Settings(serial_baudrate=TEST_BAUDRATE, hello_interval_s=0.05, silence_timeout_s=0.5)

    with TestClient(create_app(config)) as test_client:
        yield test_client


def receive_until(ws: WebSocketTestSession, type_: str, **fields: Any) -> dict[str, Any]:
    """Il primo messaggio di quel tipo (e con quei campi), saltando gli altri."""
    while True:
        message = ws.receive_json()

        if message["type"] == type_ and all(message.get(k) == v for k, v in fields.items()):
            return message


def test_healthz(client: TestClient):
    assert client.get("/api/healthz").json() == {"status": "ok"}


def test_the_ports_that_look_like_a_board_come_first(client: TestClient, monkeypatch):
    fake_ports = [
        SimpleNamespace(device="/dev/cu.Bluetooth", description="n/a", vid=None),
        SimpleNamespace(device="/dev/cu.usbserial-0001", description="CP2102", vid=0x10C4),
    ]
    monkeypatch.setattr("serial.tools.list_ports.comports", lambda: fake_ports)

    response = client.get("/api/ports")

    assert [port["device"] for port in response.json()] == [
        "/dev/cu.usbserial-0001",
        "/dev/cu.Bluetooth",
    ]
    assert response.json()[0]["likely_board"] is True


def test_connect_and_disconnect(client: TestClient, drone: FakeDrone):
    connected = client.post("/api/link", json={"port": drone.port})

    assert connected.status_code == 200
    assert connected.json() == {
        "type": "link",
        "mode": "text",
        "port": drone.port,
        "firmware": None,
        "error": None,
    }
    assert client.get("/api/link").json()["mode"] == "text"

    assert client.delete("/api/link").json()["mode"] == "closed"


def test_a_port_that_does_not_exist_is_a_conflict(client: TestClient):
    response = client.post("/api/link", json={"port": "/dev/does-not-exist"})

    assert response.status_code == 409
    assert response.json()["error"]["code"] == "link_error"


def test_streams_out_of_range_are_refused(client: TestClient):
    assert client.put("/api/link/streams", json={"imu_hz": 2000, "rc_hz": 0}).status_code == 422

    response = client.put("/api/link/streams", json={"imu_hz": 100, "rc_hz": 50})

    assert response.json() == {"imu_hz": 100, "rc_hz": 50}
    assert client.get("/api/link/streams").json() == {"imu_hz": 100, "rc_hz": 50}


def test_the_websocket_carries_state_and_telemetry(client: TestClient, drone: FakeDrone):
    with client.websocket_connect("/api/ws") as ws:
        assert ws.receive_json()["mode"] == "closed"

        client.post("/api/link", json={"port": drone.port})
        receive_until(ws, "link", mode="text")

        drone.send(b"Calibrazione giroscopio...\n")
        assert receive_until(ws, "log") == {
            "type": "log",
            "level": "info",
            "text": "Calibrazione giroscopio...",
            "source": "text",
        }

        drone.send(encode_info(1, "esp32-fc"))
        link = receive_until(ws, "link", mode="binary")
        assert link["firmware"] == {"protocol_version": 1, "name": "esp32-fc"}

        drone.send(encode_imu(Imu(42, (0.0, -0.5, 1.0), (10.0, -2.5, 0.25))))
        assert receive_until(ws, "imu") == {
            "type": "imu",
            "time_us": 42,
            "accel": {"x": 0.0, "y": -0.5, "z": 1.0},
            "gyro": {"x": 10.0, "y": -2.5, "z": 0.25},
        }

        drone.send(encode_battery(Battery(24350, 2213)))
        assert receive_until(ws, "battery") == {
            "type": "battery",
            "voltage_mv": 24350,
            "pin_mv": 2213,
        }

        drone.send(encode_log(Log(LogLevel.ERROR, "IMU persa")))
        assert receive_until(ws, "log", source="frame")["level"] == "error"


def test_alignment_out_of_range_is_refused(client: TestClient):
    assert client.put("/api/link/alignment", json={"alignment": 8}).status_code == 422


def test_alignment_without_a_drone_is_a_conflict(client: TestClient):
    assert client.get("/api/link/alignment").json() == {"alignment": None}

    response = client.put("/api/link/alignment", json={"alignment": 3})

    assert response.status_code == 409
    assert response.json()["error"]["code"] == "link_error"


def test_alignment_goes_to_the_drone_and_comes_back_as_config(client: TestClient, drone: FakeDrone):
    with client.websocket_connect("/api/ws") as ws:
        client.post("/api/link", json={"port": drone.port})
        drone.send(encode_info(1, "esp32-fc"))
        receive_until(ws, "link", mode="binary")

        response = client.put("/api/link/alignment", json={"alignment": 3})
        assert response.json() == {"alignment": 3}
        assert encode_set_alignment(3) in _wait_received(drone, encode_set_alignment(3))

        drone.send(encode_config(Config(3, 0, 0, ChannelMap())))
        assert receive_until(ws, "config") == {
            "type": "config",
            "alignment": 3,
            "deadband": 0,
            "yaw_deadband": 0,
            "channel_map": {"roll": 0, "pitch": 1, "throttle": 2, "yaw": 3, "arm": 4},
        }
        assert client.get("/api/link/alignment").json() == {"alignment": 3}


@pytest.mark.parametrize(
    "body",
    [
        {"deadband": 101, "yaw_deadband": 10},
        {"deadband": 5, "yaw_deadband": 101},
        {"deadband": -1, "yaw_deadband": 10},
        {"deadband": 5},
    ],
)
def test_deadband_out_of_range_is_refused(client: TestClient, body: dict[str, int]):
    assert client.put("/api/link/deadband", json=body).status_code == 422


def test_deadband_without_a_drone_is_a_conflict(client: TestClient):
    assert client.get("/api/link/deadband").json() == {"deadband": None, "yaw_deadband": None}

    response = client.put("/api/link/deadband", json={"deadband": 5, "yaw_deadband": 10})

    assert response.status_code == 409
    assert response.json()["error"]["code"] == "link_error"


def test_deadband_goes_to_the_drone_and_comes_back_as_config(client: TestClient, drone: FakeDrone):
    with client.websocket_connect("/api/ws") as ws:
        client.post("/api/link", json={"port": drone.port})
        drone.send(encode_info(1, "esp32-fc"))
        receive_until(ws, "link", mode="binary")

        response = client.put("/api/link/deadband", json={"deadband": 5, "yaw_deadband": 10})
        assert response.json() == {"deadband": 5, "yaw_deadband": 10}
        assert encode_set_deadband(5, 10) in _wait_received(drone, encode_set_deadband(5, 10))

        drone.send(encode_config(Config(3, 5, 10, ChannelMap())))
        assert receive_until(ws, "config") == {
            "type": "config",
            "alignment": 3,
            "deadband": 5,
            "yaw_deadband": 10,
            "channel_map": {"roll": 0, "pitch": 1, "throttle": 2, "yaw": 3, "arm": 4},
        }
        assert client.get("/api/link/deadband").json() == {"deadband": 5, "yaw_deadband": 10}


TAER = {"roll": 1, "pitch": 2, "throttle": 0, "yaw": 3, "arm": 4}


@pytest.mark.parametrize(
    "body",
    [
        TAER | {"arm": 16},
        TAER | {"roll": -1},
        TAER | {"arm": 1},  # stesso canale del roll
        {"roll": 1, "pitch": 2, "throttle": 0, "yaw": 3},
    ],
)
def test_channel_map_invalid_is_refused(client: TestClient, body: dict[str, int]):
    assert client.put("/api/link/channel-map", json=body).status_code == 422


def test_channel_map_without_a_drone_is_a_conflict(client: TestClient):
    assert client.get("/api/link/channel-map").json() == {"channel_map": None}

    response = client.put("/api/link/channel-map", json=TAER)

    assert response.status_code == 409
    assert response.json()["error"]["code"] == "link_error"


def test_channel_map_goes_to_the_drone_and_comes_back_as_config(
    client: TestClient, drone: FakeDrone
):
    taer = ChannelMap(roll=1, pitch=2, throttle=0, yaw=3, arm=4)

    with client.websocket_connect("/api/ws") as ws:
        client.post("/api/link", json={"port": drone.port})
        drone.send(encode_info(1, "esp32-fc"))
        receive_until(ws, "link", mode="binary")

        response = client.put("/api/link/channel-map", json=TAER)
        assert response.json() == TAER
        assert encode_set_channel_map(taer) in _wait_received(drone, encode_set_channel_map(taer))

        drone.send(encode_config(Config(3, 5, 10, taer)))
        assert receive_until(ws, "config")["channel_map"] == TAER
        assert client.get("/api/link/channel-map").json() == {"channel_map": TAER}


def _wait_received(drone: FakeDrone, data: bytes, timeout: float = 1.0) -> bytes:
    deadline = time.monotonic() + timeout

    while time.monotonic() < deadline:
        received = drone.received()
        if data in received:
            return received
        time.sleep(0.01)

    return drone.received()
