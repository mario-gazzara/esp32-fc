from typing import Annotated

from fastapi import Depends
from starlette.requests import HTTPConnection

from app.core.services.link_service import LinkService
from app.core.services.port_service import PortService


def get_link_service(connection: HTTPConnection) -> LinkService:
    # Uno solo per tutta l'app, creato all'avvio in main.py. HTTPConnection
    # funziona sia per le richieste HTTP sia per i WebSocket.
    service: LinkService = connection.app.state.link_service
    return service


def get_port_service() -> PortService:
    return PortService()


LinkServiceDep = Annotated[LinkService, Depends(get_link_service)]
PortServiceDep = Annotated[PortService, Depends(get_port_service)]
