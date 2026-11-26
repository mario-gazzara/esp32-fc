"""Il collegamento con il drone: apre la porta (USB o WiFi), lo tiene vivo e distribuisce i dati."""

import asyncio
import contextlib
import logging
import socket
import time
from collections.abc import AsyncGenerator
from dataclasses import dataclass
from enum import StrEnum
from urllib.parse import urlsplit

import serial

from app.core.services.blackbox_service import BlackboxDownload, BlackboxService
from app.platform.errors import Conflict
from app.protocol.frame import Frame, FrameParser, TextLine
from app.protocol.messages import (
    AxisTuning as AxisTuning,  # i router la usano da qui, senza toccare il protocollo
)
from app.protocol.messages import (
    BlackboxData,
    BlackboxRead,
    BlackboxStatus,
    ChannelMap,
    Config,
    Info,
    Message,
    Tuning,
    decode,
    encode_blackbox_read,
    encode_calibrate_gyro,
    encode_hello,
    encode_set_alignment,
    encode_set_channel_map,
    encode_set_deadband,
    encode_set_motor_direction,
    encode_set_streams,
    encode_set_tuning,
)

# La lettura dalla seriale aspetta al massimo questo tempo: ogni tanto il ciclo
# di lettura riprende il controllo, anche se il drone non manda niente.
READ_TIMEOUT_S = 0.1

logger = logging.getLogger(__name__)


class LinkMode(StrEnum):
    CLOSED = "closed"  # nessuna porta aperta
    # porta aperta, il drone stampa testo (non ha ancora risposto a HELLO)
    TEXT = "text"
    BINARY = "binary"  # il drone parla il protocollo


@dataclass(frozen=True, slots=True)
class LinkState:
    mode: LinkMode
    port: str | None = None
    info: Info | None = None  # l'ultima risposta a HELLO
    # perché la porta si è chiusa da sola (cavo staccato)
    error: str | None = None


@dataclass(frozen=True, slots=True)
class Streams:
    """Frequenze chieste al drone, 0 = non mandare."""

    imu_hz: int = 0
    rc_hz: int = 0


@dataclass(frozen=True, slots=True)
class Deadband:
    """Deadband degli stick, 0-100: roll e pitch insieme, yaw a parte."""

    deadband: int
    yaw_deadband: int


@dataclass(frozen=True, slots=True)
class MotorDirection:
    """Verso di rotazione di un motore: motor 0-3 = M1-M4."""

    motor: int
    reversed: bool


# BlackboxData no: i campioni arrivano al browser solo come registrazione intera.
type LinkEvent = LinkState | Message | TextLine | BlackboxDownload


class LinkError(Conflict):
    code = "link_error"


class LinkService:
    """
    Manda HELLO ogni secondo, così il drone passa al binario e ci resta.
    Riconosce frame e righe di testo e li passa a tutti gli iscritti (i
    WebSocket dei browser). Un iscritto lento perde dati, non rallenta gli altri.
    """

    def __init__(
        self,
        baudrate: int,
        hello_interval_s: float,
        silence_timeout_s: float,
        blackbox: BlackboxService,
        queue_size: int = 1000,
    ) -> None:
        self._baudrate = baudrate
        self._hello_interval_s = hello_interval_s
        self._silence_timeout_s = silence_timeout_s
        self._blackbox = blackbox
        self._queue_size = queue_size

        self._state = LinkState(LinkMode.CLOSED)
        self._streams = Streams()
        self._config: Config | None = None  # l'ultimo CONFIG del drone
        self._subscribers: set[asyncio.Queue[LinkEvent]] = set()

        # Gli ultimi passati agli iscritti: lo stato arriva ogni secondo uguale.
        self._published_blackbox_status: BlackboxStatus | None = None
        self._published_download: BlackboxDownload | None = None

        self._serial: serial.Serial | None = None
        self._reading = False
        self._reader: asyncio.Task[None] | None = None
        self._hello: asyncio.Task[None] | None = None
        self._last_frame_at = 0.0

        # connect e disconnect possono arrivare insieme da due richieste HTTP.
        self._lock = asyncio.Lock()

    @property
    def state(self) -> LinkState:
        return self._state

    @property
    def streams(self) -> Streams:
        return self._streams

    @property
    def config(self) -> Config | None:
        """Le impostazioni del drone collegato, None finché non le ha mandate."""
        return self._config

    async def connect(self, port: str) -> LinkState:
        """Apre la porta (chiudendo quella di prima) e comincia a mandare HELLO."""
        async with self._lock:
            await self._close()

            try:
                self._serial = await asyncio.to_thread(_open, port, self._baudrate)
            except socket.gaierror as error:
                raise LinkError(
                    f"Nessuno risponde a {port}: il drone è acceso e sulla stessa rete WiFi?"
                ) from error
            # SerialException per una porta che non c'è (o un drone WiFi che non
            # accetta); OSError se c'è ma rifiuta la configurazione (per esempio
            # una velocità che non supporta).
            except (OSError, ValueError) as error:
                raise LinkError(f"Impossibile aprire {port}: {error}") from error

            self._reading = True
            self._reader = asyncio.create_task(self._read_loop(self._serial))
            self._hello = asyncio.create_task(self._hello_loop())
            self._set_state(LinkState(LinkMode.TEXT, port=port))

            return self._state

    async def disconnect(self) -> LinkState:
        async with self._lock:
            await self._close()
            return self._state

    async def set_streams(self, streams: Streams) -> Streams:
        """Ricorda le frequenze e le manda subito, se il drone è in binario."""
        self._streams = streams

        if self._state.mode is LinkMode.BINARY:
            self._send(encode_set_streams(streams.imu_hz, streams.rc_hz))

        return self._streams

    async def set_alignment(self, alignment: int) -> int:
        """Manda il nuovo allineamento dell'IMU; il drone conferma con CONFIG."""
        self._require_binary()
        self._send(encode_set_alignment(alignment))
        return alignment

    async def set_deadband(self, deadband: Deadband) -> Deadband:
        """Manda la nuova deadband degli stick; il drone conferma con CONFIG."""
        self._require_binary()
        self._send(encode_set_deadband(deadband.deadband, deadband.yaw_deadband))
        return deadband

    async def set_channel_map(self, channel_map: ChannelMap) -> ChannelMap:
        """Manda quale canale usare per ogni comando; il drone conferma con CONFIG."""
        self._require_binary()
        self._send(encode_set_channel_map(channel_map))
        return channel_map

    async def set_tuning(self, tuning: Tuning) -> Tuning:
        """Manda PID e rate di ogni asse; il drone conferma con CONFIG."""
        self._require_binary()
        self._send(encode_set_tuning(tuning))
        return tuning

    async def set_motor_direction(self, direction: MotorDirection) -> MotorDirection:
        """Manda il verso di un motore. Nessuna conferma: l'esito arriva come LOG del drone."""
        self._require_binary()
        self._send(encode_set_motor_direction(direction.motor, direction.reversed))
        return direction

    async def calibrate_gyro(self) -> None:
        """Chiede al drone di rifare lo zero del gyro. L'esito arriva come LOG del drone."""
        self._require_binary()
        self._send(encode_calibrate_gyro())

    @contextlib.asynccontextmanager
    async def subscribe(self) -> AsyncGenerator[asyncio.Queue[LinkEvent]]:
        """Una coda con tutto quello che succede, a partire dallo stato attuale."""
        queue: asyncio.Queue[LinkEvent] = asyncio.Queue(maxsize=self._queue_size)
        queue.put_nowait(self._state)

        for event in (self._config, self._blackbox.status, self._blackbox.progress):
            if event is not None:
                queue.put_nowait(event)

        self._subscribers.add(queue)

        try:
            yield queue
        finally:
            self._subscribers.discard(queue)

    async def _close(self, error: str | None = None) -> None:
        port = self._serial
        if port is None:
            return

        self._serial = None
        self._reading = False

        if self._hello is not None:
            self._hello.cancel()
            self._hello = None

        # Il lettore si ferma da solo entro READ_TIMEOUT_S: chiudere la porta
        # mentre un thread ci sta leggendo darebbe errori a caso.
        if self._reader is not None and self._reader is not asyncio.current_task():
            await self._reader
        self._reader = None

        await asyncio.to_thread(port.close)
        self._config = None
        self._blackbox.disconnect()
        self._published_blackbox_status = None
        self._set_state(LinkState(LinkMode.CLOSED, error=error))

    async def _read_loop(self, port: serial.Serial) -> None:
        parser = FrameParser()

        while self._reading:
            try:
                data = await asyncio.to_thread(_read_available, port)
            except serial.SerialException as error:
                logger.warning("seriale chiusa: %s", error)
                await self._close(error=f"La seriale si è chiusa: {error}")
                return

            now = time.monotonic()

            for item in parser.feed(data):
                self._handle(item, now)

            if self._state.mode is LinkMode.BINARY:
                self._request_blackbox(self._blackbox.check(now))

            if (
                self._state.mode is LinkMode.BINARY
                and now - self._last_frame_at > self._silence_timeout_s
            ):
                self._set_mode(LinkMode.TEXT)

    async def _hello_loop(self) -> None:
        while True:
            self._send(encode_hello())
            await asyncio.sleep(self._hello_interval_s)

    def _handle(self, item: Frame | TextLine, now: float) -> None:
        if isinstance(item, TextLine):
            # In binario il drone non stampa testo: se ne arriva, si è resettato.
            if self._state.mode is LinkMode.BINARY:
                self._set_mode(LinkMode.TEXT)

            self._publish(item)
            return

        self._last_frame_at = now
        message = decode(item)

        if isinstance(message, Info):
            self._on_info(message)
        elif isinstance(message, Config):
            self._on_config(message)
        elif isinstance(message, BlackboxStatus):
            self._request_blackbox(self._blackbox.on_status(message, now))
        elif isinstance(message, BlackboxData):
            self._request_blackbox(self._blackbox.on_data(message, now))
        elif message is not None:
            self._publish(message)

    def _on_info(self, info: Info) -> None:
        # Le frequenze si rimandano a ogni INFO (cioè ogni secondo): il drone le
        # azzera quando torna al testo, così dopo un reset ripartono da sole.
        self._send(encode_set_streams(self._streams.imu_hz, self._streams.rc_hz))

        if self._state.mode is not LinkMode.BINARY or self._state.info != info:
            self._set_mode(LinkMode.BINARY, info)

    def _on_config(self, config: Config) -> None:
        # Arriva dopo ogni INFO, cioè ogni secondo: si passa avanti solo se cambia.
        if config != self._config:
            self._config = config
            self._publish(config)

    def _request_blackbox(self, read: BlackboxRead | None) -> None:
        if read is not None:
            self._send(encode_blackbox_read(read))

        # Si passano avanti solo i cambi: una volta al secondo e a ogni finestra.
        status = self._blackbox.status
        if status is not None and status != self._published_blackbox_status:
            self._published_blackbox_status = status
            self._publish(status)

        download = self._blackbox.progress
        if download is not None and download != self._published_download:
            self._published_download = download
            self._publish(download)

    def _send(self, data: bytes) -> None:
        if self._serial is None:
            return

        try:
            self._serial.write(data)
        except serial.SerialException as error:
            # Ci pensa il ciclo di lettura a chiudere: la stessa causa farà
            # fallire anche la prossima lettura.
            logger.warning("scrittura fallita: %s", error)

    def _require_binary(self) -> None:
        # In modalità testo il drone non ascolta i comandi.
        if self._state.mode is not LinkMode.BINARY:
            raise LinkError("Il drone non è collegato in modalità binaria")

    def _set_mode(self, mode: LinkMode, info: Info | None = None) -> None:
        # Stessa porta, modalità nuova; l'ultimo INFO resta finché non ne arriva un altro.
        self._set_state(LinkState(mode, port=self._state.port, info=info or self._state.info))

    def _set_state(self, state: LinkState) -> None:
        self._state = state
        self._publish(state)

    def _publish(self, event: LinkEvent) -> None:
        for queue in self._subscribers:
            with contextlib.suppress(asyncio.QueueFull):
                queue.put_nowait(event)


def _open(port: str, baudrate: int) -> serial.Serial:
    # baudrate conta solo per la USB: sul WiFi pyserial lo ignora.
    return serial.serial_for_url(_ipv4_url(port), baudrate=baudrate, timeout=READ_TIMEOUT_S)


def _ipv4_url(port: str) -> str:
    """socket://alphaflight.local:5760 → socket://192.168.1.11:5760; il resto com'è.

    pyserial cerca il nome anche in IPv6: l'ESP32 risponde solo in IPv4 e macOS
    aspetta fino a 5 secondi prima di arrendersi. Chiedendo solo IPv4 risponde subito.
    """
    url = urlsplit(port)

    if url.scheme != "socket" or url.hostname is None:
        return port

    address = socket.gethostbyname(url.hostname)
    netloc = address if url.port is None else f"{address}:{url.port}"

    return url._replace(netloc=netloc).geturl()


def _read_available(port: serial.Serial) -> bytes:
    # Aspetta il primo byte (al massimo READ_TIMEOUT_S), poi prende tutto
    # quello che è già arrivato, senza aspettare oltre.
    data = port.read(1)

    # Sul WiFi anche la chiusura del drone risulta "da leggere": il byte già
    # letto vale ancora (spesso è il CRC del suo ultimo messaggio), e la
    # chiusura salta fuori alla lettura dopo.
    with contextlib.suppress(serial.SerialException):
        if data and port.in_waiting:
            data += port.read(port.in_waiting)

    return data
