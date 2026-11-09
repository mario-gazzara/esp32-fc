"""Gli errori di dominio e come diventano risposte HTTP."""

from fastapi import Request
from fastapi.responses import JSONResponse


class AppError(Exception):
    """La base degli errori di dominio, con lo stato HTTP e un codice stabile."""

    status_code = 400
    code = "bad_request"

    def __init__(self, message: str) -> None:
        self.message = message
        super().__init__(message)


class Conflict(AppError):
    status_code = 409
    code = "conflict"


async def app_error_handler(request: Request, exc: Exception) -> JSONResponse:
    assert isinstance(exc, AppError)
    return JSONResponse(
        status_code=exc.status_code,
        content={"error": {"code": exc.code, "message": exc.message}},
    )
