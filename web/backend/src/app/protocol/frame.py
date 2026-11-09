"""Frame del protocollo: CRC, costruzione e riconoscimento in un flusso di byte.

Gemello di lib/fc_protocol nel firmware. Ogni frame è:

    [0xFE] [LEN] [TYPE] [PAYLOAD: LEN byte] [CRC8 su LEN, TYPE e PAYLOAD]
"""

from dataclasses import dataclass
from enum import Enum, auto

SYNC = 0xFE
MAX_PAYLOAD = 255
OVERHEAD = 4  # sync + LEN + TYPE + CRC

# Una riga di testo più lunga senza "\n" viene consegnata così com'è: il
# buffer non deve crescere all'infinito se il drone manda spazzatura.
MAX_TEXT_LINE = 512


@dataclass(frozen=True, slots=True)
class Frame:
    """Un frame con il CRC giusto. Il tipo può essere anche uno sconosciuto."""

    type: int
    payload: bytes


@dataclass(frozen=True, slots=True)
class TextLine:
    """Una riga di testo arrivata fuori dai frame: le stampe della modalità testo."""

    text: str


def crc8(data: bytes) -> int:
    """CRC-8/DVB-S2 (polinomio 0xD5), lo stesso di CRSF e del firmware."""
    crc = 0

    for byte in data:
        crc = _crc8_update(crc, byte)

    return crc


def encode_frame(type_: int, payload: bytes = b"") -> bytes:
    """Mette sync, lunghezza, tipo e CRC attorno a un payload."""
    if len(payload) > MAX_PAYLOAD:
        raise ValueError(f"payload di {len(payload)} byte, il massimo è {MAX_PAYLOAD}")

    body = bytes([len(payload), type_]) + payload
    return bytes([SYNC]) + body + bytes([crc8(body)])


class FrameParser:
    """Riconosce i frame in un flusso di byte, come FrameParser nel firmware.

    I byte fuori dai frame sono il testo che il drone stampa quando nessuno gli
    ha mandato HELLO: vengono raccolti e restituiti riga per riga. I frame con
    il CRC sbagliato vengono scartati.
    """

    def __init__(self) -> None:
        self._state = _State.WAIT_SYNC
        self._length = 0
        self._type = 0
        self._payload = bytearray()
        self._crc = 0
        self._text = bytearray()

    def feed(self, data: bytes) -> list[Frame | TextLine]:
        """Passa i byte arrivati; restituisce frame e righe completi, in ordine."""
        found: list[Frame | TextLine] = []

        for byte in data:
            item = self._feed_byte(byte)

            if item is not None:
                found.append(item)

        return found

    def _feed_byte(self, byte: int) -> Frame | TextLine | None:
        match self._state:
            case _State.WAIT_SYNC:
                if byte == SYNC:
                    self._state = _State.READ_LEN
                    return None

                return self._feed_text(byte)

            case _State.READ_LEN:
                self._length = byte
                self._crc = _crc8_update(0, byte)
                self._state = _State.READ_TYPE
                return None

            case _State.READ_TYPE:
                self._type = byte
                self._crc = _crc8_update(self._crc, byte)
                self._payload.clear()
                self._state = _State.READ_PAYLOAD if self._length > 0 else _State.READ_CRC
                return None

            case _State.READ_PAYLOAD:
                self._payload.append(byte)
                self._crc = _crc8_update(self._crc, byte)

                if len(self._payload) == self._length:
                    self._state = _State.READ_CRC

                return None

            case _State.READ_CRC:
                # Valido o no, il frame è finito: si torna a cercare il sync.
                self._state = _State.WAIT_SYNC

                if byte != self._crc:
                    return None

                return Frame(self._type, bytes(self._payload))

    def _feed_text(self, byte: int) -> TextLine | None:
        if byte == ord("\n") or len(self._text) >= MAX_TEXT_LINE:
            line = self._text.decode("utf-8", errors="replace").rstrip("\r")
            self._text.clear()

            if byte != ord("\n"):
                self._text.append(byte)

            return TextLine(line)

        self._text.append(byte)
        return None


class _State(Enum):
    WAIT_SYNC = auto()
    READ_LEN = auto()
    READ_TYPE = auto()
    READ_PAYLOAD = auto()
    READ_CRC = auto()


def _crc8_update(crc: int, byte: int) -> int:
    crc ^= byte

    for _ in range(8):
        crc = ((crc << 1) ^ 0xD5) & 0xFF if crc & 0x80 else (crc << 1) & 0xFF

    return crc
