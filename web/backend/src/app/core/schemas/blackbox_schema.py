"""La registrazione in volo, a colonne: una lista per serie, pronta per i grafici."""

from pydantic import BaseModel


class BlackboxAxisRead(BaseModel):
    setpoint: list[float]  # °/s chiesti dagli stick
    gyro: list[float]  # °/s misurati
    # Termini del PID in frazione di motore: la somma, tagliata a ±output_limit, va al mixer.
    p: list[float]
    i: list[float]
    d: list[float]


class BlackboxRecordingRead(BaseModel):
    id: int
    rate_hz: int
    output_limit: float  # OUTPUT_LIMIT del PID nel firmware
    time_s: list[float]  # dal primo campione
    roll: BlackboxAxisRead
    pitch: BlackboxAxisRead
    yaw: BlackboxAxisRead
    motors: list[list[float]]  # M1-M4, gas mandato agli ESC 0-1


class BlackboxRead(BaseModel):
    recording: BlackboxRecordingRead | None  # None: ancora nessuna scaricata
