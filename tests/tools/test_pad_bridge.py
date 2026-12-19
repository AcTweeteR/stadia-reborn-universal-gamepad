# SPDX-License-Identifier: MIT
import io
import json
from pathlib import Path
import sys
import time
import types

import pytest

companion = Path(__file__).resolve().parents[2] / "tools" / "wifi-companion"
sys.path.insert(0, str(companion))
import pad_bridge as br
import cast_ojd_gamepad as ojd
import cast_uinput_gamepad as linux
import cast_virtual_gamepad as windows


class Sink:
    def __init__(self):
        self.events = []
        self.closed = False

    def apply(self, frame):
        self.events.append(frame)

    def close(self):
        self.closed = True


def test_stadia_usb_controls_to_xinput():
    assert br.from_usb(br.DEMO[0]) == br.NEUTRAL
    assert br.from_usb(b"\x04\x00") is None
    for bit, expected in enumerate([0, 0, 0, 0, 1024, 16, 32, 128, 64, 512, 256, 32768, 16384, 8192, 4096]):
        packet = bytearray(br.DEMO[0])
        packet[2:4] = (1 << bit).to_bytes(2, "little")
        assert br.from_usb(packet)["wButtons"] == expected
    for hat, value in enumerate([1, 9, 8, 10, 2, 6, 4, 5, 0]):
        packet = bytearray(br.DEMO[0])
        packet[1] = hat
        assert br.from_usb(packet)["wButtons"] == value
    frame = br.from_usb(bytes.fromhex("03 08 00 00 01 01 ff ff 25 76 00"))
    assert [frame["sThumb"+s] for s in ("LX", "LY", "RX", "RY")] == [-32768, 32767, 32767, -32768]
    assert (frame["bLeftTrigger"], frame["bRightTrigger"]) == (37, 118)


def test_xinput_to_linux_and_mac():
    frame = br.from_usb(br.DEMO[1])
    mac = ojd.to_ojd_frame(frame)
    assert mac["buttons"] == ["South"] and mac["dpad"] == ["DpadUp", "DpadRight"]
    assert mac["axes"]["LeftTrigger"] == 1 and mac["axes"]["LeftStickY"] == 1
    values = linux.pad_values(frame)
    assert values[linux.EV_ABS, linux.ABS_Y] == 32767
    assert values[linux.EV_ABS, linux.ABS_HAT0Y] == -1
    assert values[linux.EV_ABS, linux.ABS_Z] == 255
    assert linux.report(values, {}) and not linux.report(values, values)


def test_vigem_press_release_and_shutdown(monkeypatch):
    calls = []

    class Virtual:
        def __getattr__(self, name):
            return lambda *args: calls.append((name, args))

    mask = types.SimpleNamespace(**{name: 1 << bit for bit, name in windows.BUTTON_BITS.items()})
    monkeypatch.setitem(sys.modules, "vgamepad", types.SimpleNamespace(XUSB_BUTTON=mask, VX360Gamepad=Virtual))
    monkeypatch.setattr(windows, "occupied_xinput_slots", lambda: set())
    pad = windows.ViGEmPad("Test", settle=False)
    assert br.forward(map(br.from_usb, br.DEMO), pad) == 4
    assert ("press_button", (4096,)) in calls and ("release_button", (4096,)) in calls
    assert ("left_trigger", (255,)) in calls
    assert calls[-2:] == [("reset", ()), ("update", ())]
    assert pad.pad is None


def test_silence_releases_stuck_inputs_and_identical_reports_do_not_repeat():
    held = br.from_usb(br.DEMO[1])
    pad = Sink()
    assert br.forward([held, held, None, None, held], pad, iter([0, .1, .2, .5, 1.21, 1.22]).__next__) == 3
    assert pad.events == [held, br.NEUTRAL, held, br.NEUTRAL] and pad.closed


@pytest.mark.parametrize("bad", [b'{"event":"input","type":"rpc_input","buttons":1,"id":2}\n',
                                 b'not-json\n', b"x"*65537+b"\n"])
def test_stream_failure_obliges_release(bad):
    pad = Sink()
    stream = io.BytesIO(b'{"event":"input","type":"gamepad","buttons":"0x1000","id":1}\n' + bad)
    with pytest.raises(br.InputError):
        br.forward(br.cast_frames(stream), pad)
    assert pad.events[0]["wButtons"] == 4096 and pad.events[-1] == br.NEUTRAL and pad.closed


def test_cast_and_usb_give_same_pad():
    stream = io.BytesIO(b'{"event":"input","type":"rpc_input","buttons":4105,'
                        b'"axes":{"lx":-32768,"ly":-32768},"triggers":{"l":255}}\n')
    assert [x for x in br.cast_frames(stream) if x] == [br.from_usb(br.DEMO[1])]


def test_demo_cannot_create_virtual_device(monkeypatch):
    monkeypatch.setattr(br, "open_pad", lambda *_: pytest.fail("real backend opened"))
    assert br.main([]) == 0
    with pytest.raises(SystemExit):
        br.main(["--output", "ojd"])


@pytest.mark.skipif(sys.platform == "win32", reason="POSIX pipe fixture")
def test_ojd_process_receives_held_button_then_neutral(tmp_path):
    runner = tmp_path / "fake-ojd"
    out = tmp_path / "frames"
    runner.write_text("""#!/usr/bin/env python3
import sys
assert sys.argv[1:] == ['--json','--no-color','--no-input','virtual','feed','--as','game-controller-compatible']
with open(%r, 'w') as f:
    for frame in sys.stdin:
        f.write(frame)
        f.flush()
""" % str(out))
    runner.chmod(0o700)
    pad = ojd.OJDPad("fixture", str(runner), ojd.DEFAULT_PROFILE)
    held = br.from_usb(br.DEMO[1])
    try:
        pad.apply(held)
        deadline = time.monotonic() + 3
        while not (out.is_file() and "South" in out.read_text()):
            assert time.monotonic() < deadline
            time.sleep(.02)
    finally:
        pad.close()
    assert pad._process.returncode == 0
    frames = [json.loads(line) for line in out.read_text().splitlines()]
    assert frames[-1] == ojd.to_ojd_frame(br.NEUTRAL)
