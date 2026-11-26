"""La registrazione in volo: la scarica dal drone appena c'è, a finestre di campioni."""

from dataclasses import dataclass

from app.protocol.messages import BlackboxData, BlackboxRead, BlackboxSample, BlackboxStatus


@dataclass(frozen=True, slots=True)
class BlackboxDownload:
    """A che punto è lo scaricamento della registrazione id: received campioni su total."""

    id: int
    received: int
    total: int


@dataclass(frozen=True, slots=True)
class BlackboxRecording:
    """Una registrazione scaricata intera."""

    id: int
    rate_hz: int
    samples: tuple[BlackboxSample, ...]


class BlackboxService:
    """
    Decide cosa chiedere al drone, non manda niente: LinkService gli passa i
    messaggi e manda le richieste che ne escono.

    Appena il drone ha una registrazione ferma che non abbiamo, la chiede a
    finestre di `window` campioni: la prossima quando la finestra è completa, di
    nuovo dal primo campione mancante se per `timeout_s` non arriva niente.
    """

    def __init__(self, window: int, timeout_s: float) -> None:
        self._window = window
        self._timeout_s = timeout_s

        self._status: BlackboxStatus | None = None
        self._recording: BlackboxRecording | None = None
        self._progress: BlackboxDownload | None = None

        # La registrazione in arrivo: None dove manca ancora un campione.
        self._samples: list[BlackboxSample | None] = []
        self._rate_hz = 0
        self._received = 0  # campioni arrivati di fila dal primo
        self._window_end = 0
        self._last_at = 0.0

    @property
    def status(self) -> BlackboxStatus | None:
        """L'ultimo stato mandato dal drone collegato."""
        return self._status

    @property
    def recording(self) -> BlackboxRecording | None:
        """L'ultima registrazione scaricata intera; resta anche a drone staccato."""
        return self._recording

    @property
    def progress(self) -> BlackboxDownload | None:
        """Lo scaricamento in corso o l'ultimo finito, aggiornato a ogni finestra."""
        return self._progress

    def on_status(self, status: BlackboxStatus, now: float) -> BlackboxRead | None:
        self._status = status

        # Una registrazione nuova cancella quella che stavamo scaricando.
        if status.recording or status.samples == 0:
            self._stop()
            return None

        if self._recording is not None and self._recording.id == status.id:
            return None

        if self._progress is not None and self._progress.id == status.id:
            return None

        self._samples = [None] * status.samples
        self._rate_hz = status.rate_hz
        self._received = 0
        return self._request(status.id, now)

    def on_data(self, data: BlackboxData, now: float) -> BlackboxRead | None:
        progress = self._progress
        if progress is None or data.id != progress.id or progress.received == progress.total:
            return None

        self._last_at = now

        for index, sample in enumerate(data.samples, data.first):
            if index < len(self._samples):
                self._samples[index] = sample

        while self._received < len(self._samples) and self._samples[self._received] is not None:
            self._received += 1

        if self._received < self._window_end:
            return None

        if self._received < len(self._samples):
            return self._request(progress.id, now)

        samples = tuple(sample for sample in self._samples if sample is not None)
        self._recording = BlackboxRecording(progress.id, self._rate_hz, samples)
        self._progress = BlackboxDownload(progress.id, len(samples), len(samples))
        self._samples = []
        return None

    def check(self, now: float) -> BlackboxRead | None:
        """Da chiamare spesso: richiede la finestra se il drone non risponde."""
        progress = self._progress
        if progress is None or progress.received == progress.total:
            return None

        if now - self._last_at < self._timeout_s:
            return None

        return self._request(progress.id, now)

    def disconnect(self) -> None:
        """Il drone non c'è più: lo scaricamento a metà si butta, la registrazione no."""
        self._status = None
        self._stop()

    def _stop(self) -> None:
        if self._progress is not None and self._progress.received < self._progress.total:
            self._progress = None

        self._samples = []

    def _request(self, record_id: int, now: float) -> BlackboxRead:
        total = len(self._samples)
        count = min(self._window, total - self._received)

        self._window_end = self._received + count
        self._last_at = now
        self._progress = BlackboxDownload(record_id, self._received, total)

        return BlackboxRead(record_id, self._received, count)
