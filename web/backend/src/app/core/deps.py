from typing import Annotated

from fastapi import Depends
from starlette.requests import HTTPConnection

from app.core.services.blackbox_service import BlackboxService
from app.core.services.link_service import LinkService
from app.core.services.port_service import PortService


def get_link_service(connection: HTTPConnection) -> LinkService:
    # Uno solo per tutta l'app, creato all'avvio in main.py. HTTPConnection
    # funziona sia per le richieste HTTP sia per i WebSocket.
    service: LinkService = connection.app.state.link_service
    return service


def get_blackbox_service(connection: HTTPConnection) -> BlackboxService:
    service: BlackboxService = connection.app.state.blackbox_service
    return service


def get_port_service(connection: HTTPConnection) -> PortService:
    service: PortService = connection.app.state.port_service
    return service


LinkServiceDep = Annotated[LinkService, Depends(get_link_service)]
BlackboxServiceDep = Annotated[BlackboxService, Depends(get_blackbox_service)]
PortServiceDep = Annotated[PortService, Depends(get_port_service)]
