"""L'app FastAPI: router, CORS e il collegamento con il drone."""

from collections.abc import AsyncGenerator
from contextlib import asynccontextmanager

from fastapi import FastAPI
from fastapi.middleware.cors import CORSMiddleware

from app.core.api import (
    blackbox_router,
    health_router,
    link_router,
    port_router,
    telemetry_router,
)
from app.core.services.blackbox_service import BlackboxService
from app.core.services.link_service import LinkService
from app.core.services.port_service import PortService
from app.platform.errors import AppError, app_error_handler
from app.settings import Settings, settings

API_PREFIX = "/api"


def create_app(config: Settings = settings) -> FastAPI:
    @asynccontextmanager
    async def lifespan(app: FastAPI) -> AsyncGenerator[None]:
        blackbox = BlackboxService(
            window=config.blackbox_window, timeout_s=config.blackbox_timeout_s
        )
        link = LinkService(
            baudrate=config.serial_baudrate,
            hello_interval_s=config.hello_interval_s,
            silence_timeout_s=config.silence_timeout_s,
            blackbox=blackbox,
        )
        app.state.blackbox_service = blackbox
        app.state.link_service = link

        yield

        # La porta resta aperta finché non la si chiude: va liberata, o il
        # prossimo avvio (o PlatformIO, per flashare) la troverà occupata.
        await link.disconnect()

    app = FastAPI(title="esp32-fc", lifespan=lifespan)
    app.state.port_service = PortService(config.drone_wifi_host, config.drone_wifi_port)

    app.add_middleware(
        CORSMiddleware,
        allow_origins=config.cors_origins,
        allow_methods=["*"],
        allow_headers=["*"],
    )
    app.add_exception_handler(AppError, app_error_handler)

    for module in (health_router, port_router, link_router, telemetry_router, blackbox_router):
        app.include_router(module.router, prefix=API_PREFIX)

    return app


app = create_app()
