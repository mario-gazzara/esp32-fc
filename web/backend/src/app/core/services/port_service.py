from dataclasses import dataclass

from serial.tools import list_ports

# Produttori dei chip USB-seriale delle schede ESP32: CP210x (Silicon Labs),
# CH340 (WCH), FTDI ed Espressif stessa (USB nativa di S2/S3/C3).
_BOARD_VENDOR_IDS = {0x10C4, 0x1A86, 0x0403, 0x303A}


@dataclass(frozen=True, slots=True)
class SerialPort:
    device: str
    description: str
    likely_board: bool  # il chip USB è uno di quelli delle schede ESP32


class PortService:
    def list_ports(self) -> list[SerialPort]:
        """Le porte disponibili, quelle che sembrano una scheda per prime."""
        ports = [
            SerialPort(port.device, port.description, port.vid in _BOARD_VENDOR_IDS)
            for port in list_ports.comports()
        ]

        return sorted(ports, key=lambda port: (not port.likely_board, port.device))
