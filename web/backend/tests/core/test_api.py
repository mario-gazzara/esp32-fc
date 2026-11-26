# pyright: standard
import socket
import time
from collections.abc import Iterator
from types import SimpleNamespace
from typing import Any

import pytest
from fastapi.testclient import TestClient
from starlette.testclient import WebSocketTestSession

from app.main import create_app
from app.protocol.messages import (
    AxisTuning,
    Battery,
    BlackboxAxis,
    BlackboxData,
    BlackboxRead,
    BlackboxSample,
    BlackboxStatus,
    ChannelMap,
    Config,
    Imu,
    Log,
    LogLevel,
    Tuning,
    encode_battery,
    encode_blackbox_data,
    encode_blackbox_read,
    encode_blackbox_status,
    encode_calibrate_gyro,
    encode_config,
    encode_imu,
    encode_info,
    encode_log,
    encode_set_alignment,
    encode_set_channel_map,
    encode_set_deadband,
    encode_set_motor_direction,
    encode_set_tuning,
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


def test_the_boards_come_first_then_the_drone_on_wifi(client: TestClient, monkeypatch):
    fake_ports = [
        SimpleNamespace(device="/dev/cu.Bluetooth", description="n/a", vid=None),
        SimpleNamespace(device="/dev/cu.usbserial-0001", description="CP2102", vid=0x10C4),
    ]
    monkeypatch.setattr("serial.tools.list_ports.comports", lambda: fake_ports)

    ports = client.get("/api/ports").json()

    assert [(port["device"], port["kind"], port["likely_board"]) for port in ports] == [
        ("/dev/cu.usbserial-0001", "usb", True),
        ("socket://alphaflight.local:5760", "wifi", True),
        ("/dev/cu.Bluetooth", "usb", False),
    ]
    assert ports[1]["description"] == "alphaflight.local"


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


def test_connect_over_wifi_keeps_the_name_of_the_drone(client: TestClient):
    # Un server TCP qualsiasi: la connessione riesce anche se nessuno la accetta.
    with socket.create_server(("127.0.0.1", 0)) as server:
        port = f"socket://localhost:{server.getsockname()[1]}"

        connected = client.post("/api/link", json={"port": port})

        assert connected.status_code == 200
        assert connected.json()["mode"] == "text"
        assert connected.json()["port"] == port

        client.delete("/api/link")


def test_a_drone_on_wifi_that_is_not_found_is_a_conflict(client: TestClient, monkeypatch):
    def not_found(host: str) -> str:
        raise socket.gaierror(socket.EAI_NONAME, "nodename nor servname provided, or not known")

    monkeypatch.setattr(socket, "gethostbyname", not_found)

    response = client.post("/api/link", json={"port": "socket://alphaflight.local:5760"})

    assert response.status_code == 409
    assert "stessa rete WiFi" in response.json()["error"]["message"]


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


# La taratura di un drone mai tarato.
DEFAULT_TUNING = {
    "roll": {"p": 1.44, "i": 19.6, "d": 0.0159, "rate": 200},
    "pitch": {"p": 1.51, "i": 20.5, "d": 0.018, "rate": 200},
    "yaw": {"p": 1.44, "i": 19.6, "d": 0, "rate": 200},
}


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
            "channel_map": {"roll": 0, "pitch": 1, "throttle": 2, "yaw": 3, "arm": 4, "record": 5},
            "tuning": DEFAULT_TUNING,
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
            "channel_map": {"roll": 0, "pitch": 1, "throttle": 2, "yaw": 3, "arm": 4, "record": 5},
            "tuning": DEFAULT_TUNING,
        }
        assert client.get("/api/link/deadband").json() == {"deadband": 5, "yaw_deadband": 10}


TAER = {"roll": 1, "pitch": 2, "throttle": 0, "yaw": 3, "arm": 4, "record": 5}

TUNING = {
    "roll": {"p": 1.44, "i": 19.6, "d": 0.0159, "rate": 670},
    "pitch": {"p": 1.51, "i": 20.5, "d": 0.018, "rate": 600},
    "yaw": {"p": 1.44, "i": 19.6, "d": 0, "rate": 400},
}


@pytest.mark.parametrize(
    "body",
    [
        TAER | {"arm": 16},
        TAER | {"roll": -1},
        TAER | {"arm": 1},  # stesso canale del roll
        TAER | {"record": 4},  # stesso canale dell'arm
        TAER | {"record": 16},
        {"roll": 1, "pitch": 2, "throttle": 0, "yaw": 3, "arm": 4},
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


@pytest.mark.parametrize(
    "body",
    [
        TUNING | {"roll": {"p": 10.01, "i": 19.6, "d": 0.0159, "rate": 670}},
        TUNING | {"roll": {"p": 1.44, "i": 100.1, "d": 0.0159, "rate": 670}},
        TUNING | {"pitch": {"p": 1.51, "i": 20.5, "d": 0.21, "rate": 600}},
        TUNING | {"yaw": {"p": 1.44, "i": 19.6, "d": 0, "rate": 2001}},
        TUNING | {"yaw": {"p": 1.44, "i": 19.6, "d": 0, "rate": 400.5}},
        TUNING | {"pitch": {"p": -1, "i": 20.5, "d": 0.018, "rate": 600}},
        TUNING | {"pitch": {"p": 1.51, "rate": 600}},
        {"roll": TUNING["roll"], "pitch": TUNING["pitch"]},
    ],
)
def test_tuning_out_of_range_is_refused(client: TestClient, body: dict[str, object]):
    assert client.put("/api/link/tuning", json=body).status_code == 422


def test_tuning_without_a_drone_is_a_conflict(client: TestClient):
    assert client.get("/api/link/tuning").json() == {"tuning": None}

    response = client.put("/api/link/tuning", json=TUNING)

    assert response.status_code == 409
    assert response.json()["error"]["code"] == "link_error"


def test_tuning_goes_to_the_drone_and_comes_back_as_config(client: TestClient, drone: FakeDrone):
    tuning = Tuning(
        AxisTuning(1.44, 19.6, 0.0159, 670),
        AxisTuning(1.51, 20.5, 0.018, 600),
        AxisTuning(1.44, 19.6, 0, 400),
    )

    with client.websocket_connect("/api/ws") as ws:
        client.post("/api/link", json={"port": drone.port})
        drone.send(encode_info(1, "esp32-fc"))
        receive_until(ws, "link", mode="binary")

        response = client.put("/api/link/tuning", json=TUNING)
        assert response.json() == TUNING
        assert encode_set_tuning(tuning) in _wait_received(drone, encode_set_tuning(tuning))

        drone.send(encode_config(Config(3, 5, 10, ChannelMap(), tuning)))
        assert receive_until(ws, "config")["tuning"] == TUNING
        assert client.get("/api/link/tuning").json() == {"tuning": TUNING}


@pytest.mark.parametrize(
    ("path", "body"),
    [
        ("/api/link/motors/4/direction", {"reversed": True}),
        ("/api/link/motors/-1/direction", {"reversed": True}),
        ("/api/link/motors/1/direction", {}),
    ],
)
def test_motor_direction_out_of_range_is_refused(
    client: TestClient, path: str, body: dict[str, bool]
):
    assert client.put(path, json=body).status_code == 422


def test_motor_direction_without_a_drone_is_a_conflict(client: TestClient):
    response = client.put("/api/link/motors/1/direction", json={"reversed": True})

    assert response.status_code == 409
    assert response.json()["error"]["code"] == "link_error"


def test_motor_direction_goes_to_the_drone(client: TestClient, drone: FakeDrone):
    with client.websocket_connect("/api/ws") as ws:
        client.post("/api/link", json={"port": drone.port})
        drone.send(encode_info(1, "esp32-fc"))
        receive_until(ws, "link", mode="binary")

        response = client.put("/api/link/motors/1/direction", json={"reversed": True})

        assert response.json() == {"motor": 1, "reversed": True}
        frame = encode_set_motor_direction(1, True)
        assert frame in _wait_received(drone, frame)


def test_gyro_calibration_without_a_drone_is_a_conflict(client: TestClient):
    response = client.post("/api/link/gyro/calibration")

    assert response.status_code == 409
    assert response.json()["error"]["code"] == "link_error"


def test_gyro_calibration_goes_to_the_drone(client: TestClient, drone: FakeDrone):
    with client.websocket_connect("/api/ws") as ws:
        client.post("/api/link", json={"port": drone.port})
        drone.send(encode_info(1, "esp32-fc"))
        receive_until(ws, "link", mode="binary")

        response = client.post("/api/link/gyro/calibration")

        assert response.status_code == 204
        frame = encode_calibrate_gyro()
        assert frame in _wait_received(drone, frame)


def _wait_received(drone: FakeDrone, data: bytes, timeout: float = 1.0) -> bytes:
    deadline = time.monotonic() + timeout

    while time.monotonic() < deadline:
        received = drone.received()
        if data in received:
            return received
        time.sleep(0.01)

    return drone.received()


def test_without_a_recording_the_blackbox_is_empty(client: TestClient):
    assert client.get("/api/blackbox").json() == {"recording": None}


def test_a_recording_is_downloaded_by_itself_and_served_in_columns(
    client: TestClient, drone: FakeDrone
):
    roll = BlackboxAxis(100.0, 95.5, 0.0145, 0.002, -0.0031)
    still = BlackboxAxis(0.0, 0.0, 0.0, 0.0, 0.0)
    samples = tuple(
        BlackboxSample(
            (4_294_966_500 + 1000 * n) & 0xFFFFFFFF, roll, still, still, (0.055, 0.5, 0.75, 1.0)
        )
        for n in range(3)
    )

    with client.websocket_connect("/api/ws") as ws:
        client.post("/api/link", json={"port": drone.port})
        drone.send(
            encode_info(1, "esp32-fc")
            + encode_blackbox_status(BlackboxStatus(9, 3, 3650, 1000, recording=False))
        )

        assert receive_until(ws, "blackbox_status") == {
            "type": "blackbox_status",
            "id": 9,
            "samples": 3,
            "capacity": 3650,
            "rate_hz": 1000,
            "recording": False,
        }
        read = encode_blackbox_read(BlackboxRead(9, 0, 3))
        assert read in _wait_received(drone, read)
        drone.send(encode_blackbox_data(BlackboxData(9, 0, samples)))
        receive_until(ws, "blackbox_download", received=3)

    recording = client.get("/api/blackbox").json()["recording"]

    assert recording["id"] == 9
    assert recording["rate_hz"] == 1000
    assert recording["output_limit"] == 0.25
    # micros() del drone ripassa da 0 tra il primo e il secondo campione.
    assert recording["time_s"] == pytest.approx([0.0, 0.001, 0.002])
    assert recording["roll"] == {
        "setpoint": [100.0] * 3,
        "gyro": [95.5] * 3,
        "p": [0.0145] * 3,
        "i": [0.002] * 3,
        "d": [-0.0031] * 3,
    }
    assert recording["motors"] == [[0.055] * 3, [0.5] * 3, [0.75] * 3, [1.0] * 3]
