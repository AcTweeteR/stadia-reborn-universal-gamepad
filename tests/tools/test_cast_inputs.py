# SPDX-License-Identifier: MIT
import io
import json
from pathlib import Path
import subprocess
import sys


def test_replay_both_channels():
    entry = Path(__file__).resolve().parents[2] / "tools/wifi-companion/cast_inputs.py"
    events = [
        {"event":"wifi", "secret":"REDACT"},
        {"event":"input", "type":"rpc_input", "buttons":4096, "axes":{"lx":-123}, "triggers":{"r":42}},
        {"event":"input", "type":"gamepad", "buttons":"0x00002000", "id":2, "axes":{"ry":45123, "lt":55}},
        {"event":"input", "type":"gamepad", "id":2, "buttons":0},
    ]
    data = b"invalid\n" + b"x"*80000 + b"\n" + b"".join(json.dumps(e).encode()+b"\n" for e in events)
    result = subprocess.run([sys.executable,str(entry)],input=data,capture_output=True)
    assert result.returncode == 1 and b"Invalid records: 2" in result.stderr
    assert b"REDACT" not in result.stdout + result.stderr
    a,b,c = map(json.loads,result.stdout.splitlines())
    assert a["held"] == ["a"] and a["xinput"]["sThumbLX"] == -123 and a["xinput"]["bRightTrigger"] == 42
    assert b["held"] == ["b"] and b["id"] == 2 and b["xinput"]["sThumbRY"] == 32767
    assert b["xinput"]["bLeftTrigger"] == 55 and not c["held"]
