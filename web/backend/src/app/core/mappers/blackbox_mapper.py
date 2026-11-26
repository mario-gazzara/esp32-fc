from app.core.schemas.blackbox_schema import BlackboxAxisRead, BlackboxRead, BlackboxRecordingRead
from app.core.services.blackbox_service import BlackboxRecording
from app.protocol.messages import MOTORS, BlackboxAxis

# Come OUTPUT_LIMIT in src/control/pid_controller.cpp del firmware.
PID_OUTPUT_LIMIT = 0.25


def to_blackbox_read(recording: BlackboxRecording | None) -> BlackboxRead:
    if recording is None:
        return BlackboxRead(recording=None)

    samples = recording.samples
    start = samples[0].time_us if samples else 0

    return BlackboxRead(
        recording=BlackboxRecordingRead(
            id=recording.id,
            rate_hz=recording.rate_hz,
            output_limit=PID_OUTPUT_LIMIT,
            # micros() riparte da 0 ogni 71 minuti: la differenza senza segno regge.
            time_s=[((s.time_us - start) & 0xFFFFFFFF) / 1e6 for s in samples],
            roll=_axis([s.roll for s in samples]),
            pitch=_axis([s.pitch for s in samples]),
            yaw=_axis([s.yaw for s in samples]),
            motors=[[s.motors[m] for s in samples] for m in range(MOTORS)],
        )
    )


def _axis(values: list[BlackboxAxis]) -> BlackboxAxisRead:
    return BlackboxAxisRead(
        setpoint=[v.setpoint for v in values],
        gyro=[v.gyro for v in values],
        p=[v.p for v in values],
        i=[v.i for v in values],
        d=[v.d for v in values],
    )
