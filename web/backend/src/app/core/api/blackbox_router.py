from fastapi import APIRouter

from app.core.deps import BlackboxServiceDep
from app.core.mappers.blackbox_mapper import to_blackbox_read
from app.core.schemas.blackbox_schema import BlackboxRead

router = APIRouter(prefix="/blackbox", tags=["blackbox"])


@router.get("")
async def get_blackbox(blackbox: BlackboxServiceDep) -> BlackboxRead:
    """L'ultima registrazione in volo scaricata dal drone, a colonne."""
    return to_blackbox_read(blackbox.recording)
