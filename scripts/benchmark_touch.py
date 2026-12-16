"""Measure the service JSON encoder and C++ to Python DDS path on Linux loopback."""
import json
import math
import subprocess
import sys
import time

from unitree_sdk2py.core.channel import ChannelFactoryInitialize, ChannelSubscriber
from unitree_sdk2py.idl.std_msgs.msg.dds_ import String_
from unitree_sdk2py.idl.unitree_go.msg.dds_ import MotorStates_


def report(name, samples):
    ordered = sorted(samples)
    values = [ordered[math.ceil(p * len(ordered)) - 1] / 1000 for p in (0.5, 0.95, 0.99, 1)]
    print(f"{name} (us), p50 / p95 / p99 / max:", " / ".join(f"{x:.2f}" for x in values))


def main():
    ChannelFactoryInitialize(87, "lo")
    readers = []
    samples = {"left": [], "right": []}

    def receive(side, msg):
        before = time.monotonic_ns()
        rows = json.loads(msg.data)
        end = time.monotonic_ns()
        _, sec, nsec = rows[0]["proximity"]
        samples[side].append((end - before, end - sec * 10**9 - nsec, len(msg.data)))

    try:
        for side in samples:
            for name, typ in [("touch", String_), ("state", MotorStates_)]:
                reader = ChannelSubscriber(f"rt/brainco_bench/{side}/{name}", typ)
                reader.Init((lambda m, s=side: receive(s, m)) if name == "touch" else lambda m: None)
                readers.append(reader)
        output = subprocess.check_output([sys.argv[1]], text=True, timeout=25)
    finally:
        for reader in readers:
            reader.Close()

    times = [int(line.split()[1]) for line in output.splitlines() if line.startswith("encode_ns ")]
    report("C++ encode", times)
    for side, data in samples.items():
        print(f"{side}: {len(data)}/500 samples")
    rows = samples["left"] + samples["right"]
    if not rows:
        raise SystemExit("No DDS samples received. Check loopback discovery.")
    report("Python json.loads", [r[0] for r in rows])
    report("C++ encode start to Python decode end", [r[1] for r in rows])
    print("Mean JSON bytes:", sum(r[2] for r in rows) / len(rows))
    return int(any(len(data) != 500 for data in samples.values()))


if __name__ == "__main__":
    raise SystemExit(main())
