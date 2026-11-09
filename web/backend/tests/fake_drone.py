"""Un drone finto dall'altro capo di una pseudo-seriale (pty) del sistema.

Il servizio apre `drone.port` come una seriale vera; il test manda i byte del
drone con `send` e guarda cosa ha scritto il servizio con `received`.
"""

import asyncio
import contextlib
import os
import tty


class FakeDrone:
    def __init__(self) -> None:
        self._master, self._slave = os.openpty()
        tty.setraw(self._slave)
        os.set_blocking(self._master, False)
        self.port = os.ttyname(self._slave)
        self._received = bytearray()

    def send(self, data: bytes) -> None:
        os.write(self._master, data)

    def received(self) -> bytes:
        """Tutto quello che il servizio ha scritto finora."""
        while True:
            try:
                chunk = os.read(self._master, 4096)
            except BlockingIOError, OSError:
                break

            if not chunk:
                break

            self._received += chunk

        return bytes(self._received)

    async def wait_for(self, data: bytes, timeout: float = 1.0) -> None:
        """Aspetta che il servizio abbia scritto questi byte."""
        async with asyncio.timeout(timeout):
            while data not in self.received():
                await asyncio.sleep(0.01)

    def unplug(self) -> None:
        """Come staccare il cavo: l'altro capo della seriale sparisce."""
        os.close(self._master)
        os.close(self._slave)

    def close(self) -> None:
        for fd in (self._master, self._slave):
            # Dopo unplug() sono già chiusi.
            with contextlib.suppress(OSError):
                os.close(fd)
