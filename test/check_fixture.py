"""Verify the C++ encoder without a hand, a serial port or a DDS participant."""

import json
import math
import subprocess
import sys

rows = json.loads(subprocess.check_output([sys.argv[1]]))
assert len(rows) == 5
for i, expected in enumerate(([.5, 0, 1.25], [0, .5, 1.26], [-.5, 0, 1.27])):
    assert len(rows[i]["force3d"]) == 3
    assert all(math.isclose(a, b, abs_tol=1e-6) for a, b in zip(rows[i]["force3d"], expected))
for i in range(4):
    assert rows[i]["status"] == (i + 1) << 8
    assert rows[i]["proximity"] == [100 + i, 200 + i, 3000000000 + i]
assert rows[3]["force3d"] is None
assert rows[4] == {"force3d": None, "proximity": None, "status": 0x501}
