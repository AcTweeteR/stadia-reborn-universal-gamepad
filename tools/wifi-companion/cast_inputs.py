# SPDX-License-Identifier: MIT
"""Receive local StadiaCast JSONL input events via stdin. Never log raw events."""
from __future__ import annotations

import json
import sys
from cast_gamepad import GamepadState


def normalize(event: dict) -> dict | None:
    if not isinstance(event, dict) or event.get("event") != "input":
        return None
    if event.get("type") not in ("gamepad", "rpc_input"):
        return None
    if not any(key in event for key in ("buttons", "axes", "triggers")):
        return None
    device = event.get("id", 0)
    if type(device) is not int or not 0 <= device <= 0xFFFFFFFF:
        raise ValueError("Invalid id")
    for group in ("axes", "triggers"):
        values = event.get(group, {})
        if not isinstance(values, dict) or any(type(v) is not int for v in values.values()):
            raise ValueError("Invalid controls")
    if type(event.get("buttons", 0)) not in (int, str):
        raise ValueError("Invalid buttons")
    state = GamepadState.from_event(event)
    if not 0 <= state.buttons <= 0xFFFFFFFF:
        raise ValueError("Invalid buttons")
    return {"id": device, "held": state.held(), "xinput": state.to_xinput()}


def run(stream, output):
    rejected = 0
    while line := stream.readline(65537):
        if len(line) > 65536:
            while line and not line.endswith(b"\n"):
                line = stream.readline(65537)
            rejected += 1
            continue
        try:
            frame = normalize(json.loads(line))
        except (ValueError, TypeError, RecursionError, OverflowError):
            rejected += 1
            continue
        if frame is not None:
            print(json.dumps(frame), file=output, flush=True)
    return rejected


if __name__ == "__main__":
    count = run(sys.stdin.buffer, sys.stdout)
    if count:
        print(f"Invalid records: {count}", file=sys.stderr)
        sys.exit(1)
