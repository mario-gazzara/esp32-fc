from dataclasses import dataclass
from enum import StrEnum

from serial.tools import list_ports

# Produttori dei chip USB-seriale delle schede ESP32: CP210x (Silicon Labs),
# CH340 (WCH), FTDI ed Espressif stessa (USB nativa di S2/S3/C3).
_BOARD_VENDOR_IDS = {0x10C4, 0x1A86, 0x0403, 0x303A}


class PortKind(StrEnum):
    USB = "usb"
    WIFI = "wifi"


@dataclass(frozen=True, slots=True)
class Port:
    # Quello che si passa a LinkService.connect: /dev/cu.usbserial-0001 per la
    # USB, socket://alphaflight.local:5760 per il WiFi.
    device: str
    description: str
    kind: PortKind
    likely_board: bool  # una scheda ESP32 (il WiFi lo è sempre)


class PortService:
    def __init__(self, wifi_host: str, wifi_port: int) -> None:
        # Il drone sul WiFi non si può cercare come le porte USB: c'è sempre,
        # e se non risponde lo dice Connetti.
        self._wifi = Port(f"socket://{wifi_host}:{wifi_port}", wifi_host, PortKind.WIFI, True)

    def list_ports(self) -> list[Port]:
        """Prima le schede sulla USB, poi il drone sul WiFi, poi le altre porte."""
        usb = sorted(
            (
                Port(port.device, port.description, PortKind.USB, port.vid in _BOARD_VENDOR_IDS)
                for port in list_ports.comports()
            ),
            key=lambda port: port.device,
        )
        boards = [port for port in usb if port.likely_board]
        others = [port for port in usb if not port.likely_board]

        return [*boards, self._wifi, *others]
