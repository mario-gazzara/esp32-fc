from fastapi import APIRouter

from app.core.deps import PortServiceDep
from app.core.mappers.port_mapper import to_port_read
from app.core.schemas.port_schema import PortRead

router = APIRouter(prefix="/ports", tags=["link"])


@router.get("")
async def list_ports(ports: PortServiceDep) -> list[PortRead]:
    return [to_port_read(port) for port in ports.list_ports()]
