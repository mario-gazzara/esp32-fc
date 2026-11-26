from app.core.schemas.port_schema import PortRead
from app.core.services.port_service import Port


def to_port_read(port: Port) -> PortRead:
    return PortRead(
        device=port.device,
        description=port.description,
        kind=port.kind.value,
        likely_board=port.likely_board,
    )
