# pyright: standard
from app.core.services.blackbox_service import (
    BlackboxDownload,
    BlackboxRecording,
    BlackboxService,
)
from app.protocol.messages import (
    BlackboxAxis,
    BlackboxData,
    BlackboxRead,
    BlackboxSample,
    BlackboxStatus,
)

WINDOW = 4
TIMEOUT_S = 0.5


def sample(n: int) -> BlackboxSample:
    """Un campione riconoscibile dal numero."""
    axis = BlackboxAxis(n / 10, -n / 10, n / 10000, 0.0, 0.0)
    return BlackboxSample(1000 * n, axis, axis, axis, (0.1, 0.2, 0.3, 0.4))


SAMPLES = tuple(sample(n) for n in range(10))


def stopped(record_id: int = 7, samples: int = 10) -> BlackboxStatus:
    return BlackboxStatus(record_id, samples, 100, 1000, recording=False)


def data(first: int, last: int, record_id: int = 7) -> BlackboxData:
    return BlackboxData(record_id, first, SAMPLES[first:last])


def service() -> BlackboxService:
    return BlackboxService(window=WINDOW, timeout_s=TIMEOUT_S)


def test_a_stopped_recording_is_asked_from_the_first_window():
    blackbox = service()

    assert blackbox.on_status(stopped(), 0.0) == BlackboxRead(7, 0, 4)
    assert blackbox.progress == BlackboxDownload(7, 0, 10)


def test_nothing_is_asked_while_recording_or_without_samples():
    blackbox = service()

    assert blackbox.on_status(BlackboxStatus(7, 10, 100, 1000, recording=True), 0.0) is None
    assert blackbox.on_status(stopped(samples=0), 0.0) is None
    assert blackbox.progress is None


def test_each_complete_window_asks_the_next_up_to_the_whole_recording():
    blackbox = service()
    blackbox.on_status(stopped(), 0.0)

    assert blackbox.on_data(data(0, 2), 0.1) is None  # finestra a metà
    assert blackbox.on_data(data(2, 4), 0.1) == BlackboxRead(7, 4, 4)
    assert blackbox.progress == BlackboxDownload(7, 4, 10)
    assert blackbox.on_data(data(4, 8), 0.2) == BlackboxRead(7, 8, 2)
    assert blackbox.on_data(data(8, 10), 0.3) is None

    assert blackbox.recording == BlackboxRecording(7, 1000, SAMPLES)
    assert blackbox.progress == BlackboxDownload(7, 10, 10)


def test_a_downloaded_recording_is_not_asked_again():
    blackbox = service()
    blackbox.on_status(stopped(samples=4), 0.0)
    blackbox.on_data(data(0, 4), 0.1)

    assert blackbox.on_status(stopped(samples=4), 1.0) is None
    assert blackbox.check(5.0) is None


def test_the_status_during_a_download_does_not_restart_it():
    blackbox = service()
    blackbox.on_status(stopped(), 0.0)
    blackbox.on_data(data(0, 4), 0.1)

    assert blackbox.on_status(stopped(), 1.0) is None
    assert blackbox.progress == BlackboxDownload(7, 4, 10)


def test_without_answer_the_window_is_asked_again_from_the_first_missing_sample():
    blackbox = service()
    blackbox.on_status(stopped(), 0.0)
    blackbox.on_data(data(0, 2), 0.1)

    assert blackbox.check(0.1 + TIMEOUT_S - 0.01) is None
    assert blackbox.check(0.1 + TIMEOUT_S) == BlackboxRead(7, 2, 4)


def test_samples_of_another_recording_are_ignored():
    blackbox = service()
    blackbox.on_status(stopped(), 0.0)

    assert blackbox.on_data(data(0, 4, record_id=8), 0.1) is None
    assert blackbox.progress == BlackboxDownload(7, 0, 10)


def test_a_new_recording_replaces_the_one_being_downloaded():
    blackbox = service()
    blackbox.on_status(stopped(), 0.0)
    blackbox.on_data(data(0, 4), 0.1)

    assert blackbox.on_status(BlackboxStatus(8, 3, 100, 1000, recording=True), 1.0) is None
    assert blackbox.progress is None
    assert blackbox.on_status(stopped(record_id=8, samples=3), 2.0) == BlackboxRead(8, 0, 3)


def test_a_disconnect_drops_the_half_download_but_keeps_the_recording():
    blackbox = service()
    blackbox.on_status(stopped(samples=4), 0.0)
    blackbox.on_data(data(0, 4), 0.1)
    blackbox.on_status(stopped(record_id=8), 1.0)

    blackbox.disconnect()

    assert blackbox.status is None
    assert blackbox.progress is None
    assert blackbox.recording == BlackboxRecording(7, 1000, SAMPLES[:4])
    # Ricollegati: si riparte da capo.
    assert blackbox.on_status(stopped(record_id=8), 2.0) == BlackboxRead(8, 0, 4)
