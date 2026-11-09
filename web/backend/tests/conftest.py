# pyright: standard
from collections.abc import Iterator

import pytest

from tests.fake_drone import FakeDrone

# Una pty non accetta i 921600 baud del drone vero (su macOS non sono una
# velocità standard): ai test basta una qualsiasi.
TEST_BAUDRATE = 115200


@pytest.fixture
def drone() -> Iterator[FakeDrone]:
    fake = FakeDrone()
    yield fake
    fake.close()
