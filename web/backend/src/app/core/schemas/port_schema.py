from pydantic import BaseModel


class PortRead(BaseModel):
    device: str
    description: str
    likely_board: bool
