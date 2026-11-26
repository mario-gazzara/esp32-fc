from typing import Literal

from pydantic import BaseModel


class PortRead(BaseModel):
    device: str
    description: str
    kind: Literal["usb", "wifi"]
    likely_board: bool
