from app.core.schemas.port_schema import PortRead
from app.core.services.port_service import SerialPort


def to_port_read(port: SerialPort) -> PortRead:
    return PortRead(
        device=port.device, description=port.description, likely_board=port.likely_board
    )
