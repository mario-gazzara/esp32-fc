from typing import Annotated, Literal, Self

from pydantic import BaseModel, Field, model_validator

from app.protocol.messages import (
    ALIGNMENT_COUNT,
    CHANNELS,
    MAX_D,
    MAX_DEADBAND,
    MAX_I,
    MAX_IMU_HZ,
    MAX_P,
    MAX_RATE,
    MAX_RC_HZ,
    MOTORS,
)

# Un motore nell'URL: 0-3 = M1-M4.
MotorIndex = Annotated[int, Field(ge=0, lt=MOTORS)]


class FirmwareRead(BaseModel):
    protocol_version: int
    name: str


class LinkRead(BaseModel):
    """Stato del collegamento: closed (nessuna porta), text (il drone stampa testo),
    binary (il drone parla il protocollo)."""

    type: Literal["link"] = "link"
    mode: Literal["closed", "text", "binary"]
    port: str | None
    firmware: FirmwareRead | None
    error: str | None


class LinkConnect(BaseModel):
    port: str = Field(min_length=1)


class StreamsWrite(BaseModel):
    imu_hz: int = Field(ge=0, le=MAX_IMU_HZ)
    rc_hz: int = Field(ge=0, le=MAX_RC_HZ)


class StreamsRead(BaseModel):
    imu_hz: int
    rc_hz: int


class AlignmentWrite(BaseModel):
    """Come è montata l'IMU: bit 0-1 dove punta la freccia X del chip (0 avanti,
    1 destra, 2 dietro, 3 sinistra), bit 2 chip capovolto."""

    alignment: int = Field(ge=0, lt=ALIGNMENT_COUNT)


class AlignmentRead(BaseModel):
    alignment: int | None  # None: il drone non l'ha ancora detto


class DeadbandWrite(BaseModel):
    """Deadband degli stick: deadband per roll e pitch, yaw_deadband per lo yaw."""

    deadband: int = Field(ge=0, le=MAX_DEADBAND)
    yaw_deadband: int = Field(ge=0, le=MAX_DEADBAND)


class DeadbandRead(BaseModel):
    # None: il drone non l'ha ancora detto
    deadband: int | None
    yaw_deadband: int | None


class ChannelMapWrite(BaseModel):
    """Il canale della radio di ogni comando, 0-15 (0 = CH1), ognuno diverso."""

    roll: int = Field(ge=0, lt=CHANNELS)
    pitch: int = Field(ge=0, lt=CHANNELS)
    throttle: int = Field(ge=0, lt=CHANNELS)
    yaw: int = Field(ge=0, lt=CHANNELS)
    arm: int = Field(ge=0, lt=CHANNELS)
    record: int = Field(ge=0, lt=CHANNELS)  # interruttore della registrazione in volo

    @model_validator(mode="after")
    def check_distinct(self) -> Self:
        # Il drone ignorerebbe la mappa: meglio dirlo subito con un 422.
        channels = [self.roll, self.pitch, self.throttle, self.yaw, self.arm, self.record]
        if len(set(channels)) != len(channels):
            raise ValueError("Due comandi non possono stare sullo stesso canale")
        return self


class ChannelMapRead(BaseModel):
    roll: int
    pitch: int
    throttle: int
    yaw: int
    arm: int
    record: int


class MotorDirectionWrite(BaseModel):
    reversed: bool


class MotorDirectionRead(BaseModel):
    motor: int  # 0-3 = M1-M4
    reversed: bool


class DroneChannelMapRead(BaseModel):
    channel_map: ChannelMapRead | None  # None: il drone non l'ha ancora detta


class AxisTuningWrite(BaseModel):
    """P, I e D in millesimi di motore (tempo in secondi); rate: i °/s con lo stick
    tutto da una parte."""

    p: float = Field(ge=0, le=MAX_P)
    i: float = Field(ge=0, le=MAX_I)
    d: float = Field(ge=0, le=MAX_D)
    rate: int = Field(ge=0, le=MAX_RATE)


class TuningWrite(BaseModel):
    roll: AxisTuningWrite
    pitch: AxisTuningWrite
    yaw: AxisTuningWrite


class AxisTuningRead(BaseModel):
    p: float
    i: float
    d: float
    rate: int  # °/s


class TuningRead(BaseModel):
    roll: AxisTuningRead
    pitch: AxisTuningRead
    yaw: AxisTuningRead


class DroneTuningRead(BaseModel):
    tuning: TuningRead | None  # None: il drone non l'ha ancora detta
