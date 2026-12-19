# SPDX-License-Identifier: MIT
"""Map original Stadia USB or a local StadiaCast JSONL stream to one virtual gamepad."""
from __future__ import annotations

import argparse
from contextlib import contextmanager
import json
import os
from pathlib import Path
import queue
import sys
import threading
import time

from cast_errors import SetupError
from cast_gamepad import Button, GamepadState
from cast_inputs import normalize

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from diagnostics.stadia_input import DEMO, InputError, decode, usb_reader  # noqa: E402

HATS = (1, 9, 8, 10, 2, 6, 4, 5, 0)
NEUTRAL = GamepadState().to_xinput()


def from_usb(data):
    sample = decode(data)
    if sample is None:
        return None
    mask = HATS[sample.hat]
    for name in sample.buttons:
        if name in Button.__members__:
            mask |= int(Button[name])
    lx, ly, rx, ry, lt, rt = sample.axes

    def axis(value):
        return round(max(-127, value) * (32768 if value < 0 else 32767) / 127)

    return GamepadState(mask, axis(lx - 128), axis(128 - ly), axis(rx - 128),
                        axis(128 - ry), lt, rt).to_xinput()


def usb_frames(read):
    while True:
        try:
            yield from_usb(read())
        except ValueError:
            raise InputError("layout") from None


def cast_frames(stream, *, own=False):
    # A worker keeps the neutral timeout active when the upstream pipe stalls.
    events = queue.Queue(maxsize=32)

    def producer():
        try:
            while line := stream.readline(65537):
                if len(line) > 65536:
                    raise ValueError()
                event = normalize(json.loads(line))
                if event is not None:
                    events.put(event)
        except (ValueError, TypeError, RecursionError, OverflowError, OSError):
            events.put(InputError("invalid event"))
        finally:
            if own:
                stream.close()
            events.put(None)

    threading.Thread(target=producer, daemon=True).start()
    device = None
    while True:
        try:
            event = events.get(timeout=0.04)
        except queue.Empty:
            yield None
            continue
        if event is None:
            return
        if isinstance(event, InputError):
            raise event
        if device is None:
            device = event["id"]
        if device != event["id"]:
            raise InputError("multiple")
        yield event["xinput"]


def open_pad(backend):
    if backend == "ojd" and sys.platform == "darwin":
        from cast_ojd_gamepad import OJDPad, DEFAULT_PROFILE
        for directory in (Path("/Applications"), Path.home() / "Applications"):
            path = directory / "OpenJoystickDriver.app/Contents/MacOS/OpenJoystickDriver"
            if path.is_file():
                return OJDPad("Stadia", str(path), DEFAULT_PROFILE)
        raise SetupError("Se necesita OpenJoystickDriver instalado en Aplicaciones.")
    if backend == "uinput" and sys.platform.startswith("linux"):
        from cast_uinput_gamepad import UinputPad
        return UinputPad("Stadia")
    if backend == "vigem" and sys.platform == "win32":
        from cast_virtual_gamepad import ViGEmPad
        return ViGEmPad("Stadia", settle=False)
    raise SetupError("El adaptador no corresponde a este sistema.")


def forward(frames, pad, clock=time.monotonic):
    last = None
    seen = 0
    start = valid = clock()
    errors = threading.Event()
    try:
        if hasattr(pad, "on_error"):
            pad.on_error(lambda _: errors.set())
        for frame in frames:
            now = clock()
            if errors.is_set():
                raise SetupError("Se perdió el mando virtual.")
            if frame is None:
                if not seen and now - start > 10:
                    raise InputError("empty")
                if last is not None and last != NEUTRAL and now - valid >= 1.0:
                    pad.apply(dict(NEUTRAL))
                    last = NEUTRAL
                continue
            seen += 1
            valid = now
            if frame != last:
                pad.apply(frame)
                last = frame
        if not seen:
            raise InputError("empty")
        return seen
    finally:
        try:
            pad.apply(dict(NEUTRAL))
        finally:
            pad.close()


@contextmanager
def source(name):
    if name == "usb":
        with usb_reader() as read:
            yield usb_frames(read)
    elif name == "cast":
        # A separate file object avoids locking the interpreter's buffered stdin
        # on Ctrl+C while a long-lived upstream is waiting for its next event.
        stream = os.fdopen(os.dup(sys.stdin.fileno()), "rb")
        yield cast_frames(stream, own=True)
    else:
        yield (from_usb(data) for data in DEMO)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", choices=("demo", "usb", "cast"), default="demo")
    parser.add_argument("--output", choices=("check", "ojd", "uinput", "vigem"), default="check")
    args = parser.parse_args(argv)
    if args.source == "demo" and args.output != "check":
        parser.error("La demostración solo admite --output check.")
    try:
        with source(args.source) as frames:
            if args.output == "check":
                until = time.monotonic() + 8
                count = 0
                for frame in frames:
                    count += frame is not None
                    if time.monotonic() >= until:
                        break
                print(json.dumps({"input_frames": count, "source": args.source, "virtual_pad": False}))
                return 0 if count else 1
            forward(frames, open_pad(args.output))
        return 0
    except KeyboardInterrupt:
        return 130
    except (InputError, SetupError) as exc:
        print(str(exc), file=sys.stderr)
    except (ImportError, OSError, RuntimeError):
        print("Comprueba los permisos, la conexión y el controlador del sistema.", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
