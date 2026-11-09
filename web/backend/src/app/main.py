"""L'app FastAPI: router, CORS e il collegamento con il drone."""

from collections.abc import AsyncGenerator
from contextlib import asynccontextmanager

from fastapi import FastAPI
from fastapi.middleware.cors import CORSMiddleware

from app.core.api import health_router, link_router, port_router, telemetry_router
from app.core.services.link_service import LinkService
from app.platform.errors import AppError, app_error_handler
from app.settings import Settings, settings

API_PREFIX = "/api"


def create_app(config: Settings = settings) -> FastAPI:
    @asynccontextmanager
    async def lifespan(app: FastAPI) -> AsyncGenerator[None]:
        link = LinkService(
            baudrate=config.serial_baudrate,
            hello_interval_s=config.hello_interval_s,
            silence_timeout_s=config.silence_timeout_s,
        )
        app.state.link_service = link

        yield

        # La porta resta aperta finché non la si chiude: va liberata, o il
        # prossimo avvio (o PlatformIO, per flashare) la troverà occupata.
        await link.disconnect()

    app = FastAPI(title="esp32-fc", lifespan=lifespan)

    app.add_middleware(
        CORSMiddleware,
        allow_origins=config.cors_origins,
        allow_methods=["*"],
        allow_headers=["*"],
    )
    app.add_exception_handler(AppError, app_error_handler)

    for module in (health_router, port_router, link_router, telemetry_router):
        app.include_router(module.router, prefix=API_PREFIX)

    return app


app = create_app()
