"""I frame di riferimento del firmware, letti da test/common/fc_protocol_vectors.h.

Lo stesso file lo usano i test C++: se una delle due parti cambia formato, i
test dell'altra se ne accorgono.
"""

import re
from pathlib import Path

VECTORS_FILE = Path(__file__).parents[4] / "test" / "common" / "fc_protocol_vectors.h"

_LINE = re.compile(r'\{"(\w+)", "([0-9A-Fa-f ]+)"\}')


def load_vectors() -> dict[str, bytes]:
    found = {name: bytes.fromhex(hex_) for name, hex_ in _LINE.findall(VECTORS_FILE.read_text())}

    if not found:
        raise RuntimeError(f"nessun vettore trovato in {VECTORS_FILE}")

    return found


VECTORS = load_vectors()
