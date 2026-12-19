# SPDX-License-Identifier: MIT
"""Read only standard gamepad input reports. Keep no serials, paths or captures."""
from __future__ import annotations

from contextlib import contextmanager
from dataclasses import dataclass
from threading import Lock
from time import monotonic

VID, PID = 0x18D1, 0x9400
BUTTONS = ("CAPTURE", "ASSISTANT", "L2", "R2", "STADIA", "MENU", "OPTIONS", "R3",
           "L3", "R1", "L1", "Y", "X", "B", "A")
MEDIA = ("VOL+", "VOL-", "PLAY")
HAT = ("N", "NE", "E", "SE", "S", "SW", "W", "NW")
AXES = ("LX", "LY", "RX", "RY", "LT", "RT")
DEMO = (
    bytes.fromhex("03 08 00 00 80 80 80 80 00 00 00"),
    bytes.fromhex("03 01 04 40 01 ff 80 80 ff 00 01"),
    bytes.fromhex("03 06 08 20 ff 01 80 80 00 ff 00"),
    bytes.fromhex("03 08 00 00 80 80 80 80 00 00 00"),
)
_busy = Lock()


class InputError(RuntimeError):
    """Short codes suitable for localization without logging user information."""


@dataclass(frozen=True)
class Sample:
    buttons: tuple[str, ...]
    hat: int
    axes: tuple[int, ...]


def decode(packet: bytes) -> Sample | None:
    if not packet or packet[0] != 3:
        return None  # battery and other reports
    if len(packet) not in (10, 11) or packet[1] > 15 or packet[3] & 128:
        raise ValueError("invalid input layout")
    bits = int.from_bytes(packet[2:4], "little")
    pressed = tuple(name for i, name in enumerate(BUTTONS) if bits & (1 << i))
    if len(packet) == 11:
        pressed += tuple(name for i, name in enumerate(MEDIA) if packet[10] & (1 << i))
    return Sample(pressed, min(8, packet[1]), tuple(packet[4:10]))


def select_path(devices):
    matches = {
        row["path"] for row in devices
        if row.get("vendor_id") == VID and row.get("product_id") == PID
        and row.get("bus_type") == 1 and row.get("usage_page") == 1
        and row.get("usage") == 5 and row.get("path")
    }
    if len(matches) != 1:
        raise InputError("multiple" if matches else "absent")
    return matches.pop()


@contextmanager
def usb_reader():
    if not _busy.acquire(blocking=False):
        raise InputError("busy")
    try:
        try:
            import hid
            path = select_path(hid.enumerate(VID, PID))
            device = hid.device()
            device.open_path(path)
        except (ImportError, OSError, ValueError):
            raise InputError("unavailable") from None

        def read():
            try:
                return bytes(device.read(64, 40))
            except (OSError, ValueError):
                raise InputError("disconnected") from None

        try:
            yield read
        finally:
            device.close()
    finally:
        _busy.release()


def packets(read, seconds=8.0):
    stop = monotonic() + seconds
    while monotonic() < stop:
        yield read()


def summarize(records, *, mock: bool):
    count = invalid = other = 0
    pressed, hats = set(), set()
    low, high = [255] * 6, [0] * 6
    for data in records:
        if not data:
            continue
        try:
            s = decode(data)
        except ValueError:
            invalid += 1
            continue
        if s is None:
            other += 1
            continue
        count += 1
        pressed.update(s.buttons)
        if s.hat < 8:
            hats.add(HAT[s.hat])
        for i, value in enumerate(s.axes):
            low[i] = min(low[i], value)
            high[i] = max(high[i], value)
    if not count:
        raise InputError("layout" if invalid or other else "empty")
    return dict(mock=mock, installation_allowed=False, reports=count, malformed=invalid,
                other=other, buttons=sorted(pressed), dpad=[p for p in HAT if p in hats],
                ranges={axis: [low[i], high[i]] for i, axis in enumerate(AXES)})


def sample_usb(*, mock: bool):
    if mock:
        return summarize(DEMO, mock=True)
    with usb_reader() as read:
        return summarize(packets(read), mock=False)
