from fastapi import APIRouter, WebSocket, WebSocketDisconnect

from app.core.deps import LinkServiceDep
from app.core.mappers.telemetry_mapper import to_telemetry_event

router = APIRouter(tags=["link"])


@router.websocket("/ws")
async def telemetry(websocket: WebSocket, link: LinkServiceDep) -> None:
    """Tutto quello che succede sul collegamento, un messaggio JSON per evento."""
    await websocket.accept()

    async with link.subscribe() as events:
        try:
            while True:
                event = to_telemetry_event(await events.get())

                if event is not None:
                    await websocket.send_text(event.model_dump_json())
        except WebSocketDisconnect:
            pass
