"""Read-only check of both hands via unitree_sdk2py on a PC."""

import argparse
from collections import Counter
import json
import math
from time import monotonic, sleep

from unitree_sdk2py.core.channel import ChannelFactoryInitialize, ChannelSubscriber
from unitree_sdk2py.idl.std_msgs.msg.dds_ import String_
from unitree_sdk2py.idl.unitree_go.msg.dds_ import MotorStates_

DIGITS = ("thumb", "index", "middle", "ring", "pinky")
MOTOR_STATES = {0: "idle", 1: "running", 2: "stall", 3: "turbo", 255: "unknown"}


def validate(rows):
    if not isinstance(rows, list) or len(rows) != 5:
        raise ValueError("Expected five fingertip samples")
    for row in rows:
        status = row["status"]
        if type(status) is not int or not 0 <= status <= 65535:
            raise ValueError("Expected uint16 status")
        for field in ("force3d", "proximity"):
            vec = row[field]
            if vec is None:
                continue
            if not isinstance(vec, list) or len(vec) != 3:
                raise ValueError(field)
            for value in vec:
                if field == "proximity":
                    if type(value) is not int or not 0 <= value <= 4294967295:
                        raise ValueError(field)
                elif type(value) not in (float, int) or not math.isfinite(value):
                    raise ValueError(field)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--net", required=True)
    parser.add_argument("--side", choices=("both", "left", "right"), default="both")
    parser.add_argument("--seconds", type=float, default=5)
    args = parser.parse_args()
    if not 1 <= args.seconds <= 120:
        parser.error("Choose a sampling time between 1 and 120 seconds")
    ChannelFactoryInitialize(0, args.net)
    readers = []
    samples = {}
    try:
        for side in (("left", "right") if args.side == "both" else (args.side,)):
            for name, typ in (("state", MotorStates_), ("touch", String_)):
                topic = f"rt/brainco/{side}/{name}"
                samples[topic] = []
                reader = ChannelSubscriber(topic, typ)
                reader.Init(lambda m, t=topic: samples[t].append((monotonic(), m)))
                readers.append(reader)
        sleep(1.5)
        start = monotonic()
        sleep(args.seconds)
        end = monotonic()
    finally:
        for reader in readers:
            reader.Close()

    passed = True
    for topic, received in samples.items():
        data = [(t, m) for t, m in received if start <= t <= end]
        times = [start] + [t for t, _ in data] + [end]
        gap = max(b - a for a, b in zip(times, times[1:]))
        print(f"{topic}: {len(data)/(end-start):.1f} Hz, max gap {gap*1000:.0f} ms")
        if gap > 0.25 or not data:
            passed = False
        if topic.endswith("/state"):
            if any(len(m.states) != 6 or any(not s.reserve for s in m.states) for _, m in data):
                print("  malformed motor state")
                passed = False
                continue
            if data:
                codes = [s.reserve[0] for s in data[-1][1].states]
                print("  latest motor states:", [MOTOR_STATES.get(c, c) for c in codes])
                invalid = {s.reserve[0] for _, m in data for s in m.states} - MOTOR_STATES.keys()
                if invalid:
                    print("  unexpected motor state codes:", sorted(invalid))
                    passed = False
            continue
        previous = [None] * 5
        updates = [0] * 5
        advanced = [start] * 5
        errors = [Counter() for _ in DIGITS]
        for t, msg in data:
            try:
                rows = json.loads(msg.data)
                validate(rows)
            except (ValueError, KeyError, TypeError, OverflowError, RecursionError):
                passed = False
                print("  malformed touch frame")
                continue
            for i, row in enumerate(rows):
                sequence, flags = divmod(row["status"], 256)
                if t - advanced[i] > 0.25:
                    errors[i]["stale"] += 1
                if previous[i] is not None and sequence != previous[i]:
                    advanced[i] = t
                    updates[i] += 1
                previous[i] = sequence
                if flags:
                    errors[i][hex(flags)] += 1
                elif row["force3d"] is None or row["proximity"] is None:
                    errors[i]["missing"] += 1
        if len(data) > 1 and data[-1][0] > data[0][0]:
            span = data[-1][0] - data[0][0]
            print("  observed sequence changes (Hz), thumb to pinky:", [round(n / span, 1) for n in updates])
        for name, last, issues in zip(DIGITS, advanced, errors):
            if end - last > 0.25:
                issues["stale at end"] += 1
            if issues:
                print(f"  {name}: {dict(issues)}")
                passed = False
    print("PASS" if passed else "CHECK FAILED")
    return 0 if passed else 1


if __name__ == "__main__":
    raise SystemExit(main())
