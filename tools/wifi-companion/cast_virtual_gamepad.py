# SPDX-License-Identifier: MIT
# Stadiacast 8bca563f, see STADIACAST-LICENSE.txt. Local imports adapted for SUF.
"""Windows XInput adapter extracted from Stadiacast virtual_gamepad.py."""
from __future__ import annotations

import sys
import threading
import time
from collections.abc import Callable
from typing import Any

from cast_errors import SetupError

#: XInput ``wButtons`` bit -> ``vgamepad.XUSB_BUTTON`` name, 1:1 with the mask. Bits 12..15 carry
#: A/B/X/Y; bit 11 is unused by XInput (Stadia's Capture has no equivalent), bit 10 is the guide.
BUTTON_BITS: dict[int, str] = {
    0: "XUSB_GAMEPAD_DPAD_UP",
    1: "XUSB_GAMEPAD_DPAD_DOWN",
    2: "XUSB_GAMEPAD_DPAD_LEFT",
    3: "XUSB_GAMEPAD_DPAD_RIGHT",
    4: "XUSB_GAMEPAD_START",
    5: "XUSB_GAMEPAD_BACK",
    6: "XUSB_GAMEPAD_LEFT_THUMB",
    7: "XUSB_GAMEPAD_RIGHT_THUMB",
    8: "XUSB_GAMEPAD_LEFT_SHOULDER",
    9: "XUSB_GAMEPAD_RIGHT_SHOULDER",
    10: "XUSB_GAMEPAD_GUIDE",
    12: "XUSB_GAMEPAD_A",
    13: "XUSB_GAMEPAD_B",
    14: "XUSB_GAMEPAD_X",
    15: "XUSB_GAMEPAD_Y",
}

def occupied_xinput_slots() -> set[int]:
    """Which of XInput's players 0..3 have a pad right now (Windows; empty elsewhere)."""
    if sys.platform != "win32":
        return set()
    import ctypes

    class _Gamepad(ctypes.Structure):
        _fields_ = [
            ("wButtons", ctypes.c_ushort),
            ("bLeftTrigger", ctypes.c_ubyte),
            ("bRightTrigger", ctypes.c_ubyte),
            ("sThumbLX", ctypes.c_short),
            ("sThumbLY", ctypes.c_short),
            ("sThumbRX", ctypes.c_short),
            ("sThumbRY", ctypes.c_short),
        ]

    class _State(ctypes.Structure):
        _fields_ = [("dwPacketNumber", ctypes.c_ulong), ("Gamepad", _Gamepad)]

    for name in ("xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"):
        try:
            lib = ctypes.WinDLL(name)
        except OSError:
            continue
        lib.XInputGetState.argtypes = [ctypes.c_ulong, ctypes.POINTER(_State)]
        lib.XInputGetState.restype = ctypes.c_ulong
        state = _State()
        return {i for i in range(4) if lib.XInputGetState(i, ctypes.byref(state)) == 0}
    return set()


def wait_until_plugged_in(
    update: Callable[[], None], timeout: float = 10.0, sleep: Callable[[float], None] = time.sleep
) -> None:
    """Send the first report once Windows has finished plugging the new pad in.

    ViGEm answers ``VIGEM_ERROR_TARGET_NOT_PLUGGED_IN`` to a report sent before the plug-in
    completes, which takes a moment after the target is added (seconds on a slow machine). A pad
    still unplugged at ``timeout`` means a Windows without the Xbox 360 controller driver the pad
    binds to (Windows Server): a ``SetupError`` that says so.
    """
    deadline = time.monotonic() + timeout
    while True:
        try:
            update()
            return
        except RuntimeError as e:
            if "NOT_PLUGGED_IN" not in str(e):
                raise
            if time.monotonic() >= deadline:
                raise SetupError(
                    f"Windows did not plug the pad in within {timeout:g} s ({e}): a ViGEm pad binds to"
                    " Windows' own Xbox 360 controller driver, which desktop Windows 10 and 11 have"
                    " and Windows Server lacks"
                ) from e
            sleep(0.1)


class ViGEmPad:
    """One ViGEm Xbox 360 pad. Create it off the event loop: the wake-up dance sleeps."""

    #: How long XInput may take to show a new pad's player (seconds); it is there within a few
    #: hundredths of a second.
    PLAYER_WAIT = 2.0
    #: One pad is plugged in at a time. A pad learns its XInput player from which one appeared
    #: since it looked, and two controllers that wake together would each take the lower of the
    #: two new players for its own.
    _plugging = threading.Lock()

    def __init__(self, label: str, *, settle: bool = True) -> None:
        import vgamepad as vg  # Windows only; the import itself fails elsewhere

        self.label = label
        self._buttons = {bit: getattr(vg.XUSB_BUTTON, name) for bit, name in BUTTON_BITS.items()}
        self.mask = 0
        self.slot: int | None = None
        with self._plugging:
            before = occupied_xinput_slots()
            self.pad: Any = vg.VX360Gamepad()
            wait_until_plugged_in(self.pad.update)
            if settle:
                self.slot = self._player(before)
        if settle:
            self._settle()

    def _player(self, before: set[int]) -> int | None:
        """The XInput player this pad landed on: the one that appeared since ``before``."""
        deadline = time.monotonic() + self.PLAYER_WAIT
        while True:
            new = occupied_xinput_slots() - before
            if new or time.monotonic() >= deadline:
                return min(new, default=None)
            time.sleep(0.02)

    def _settle(self) -> None:
        # Until a report changes something, a fresh pad exposes uninitialised stick values (a
        # constant phantom drift), and XInput takes a moment to follow a new one: alternate a
        # tiny deflection with a neutral report, then leave it neutral.
        time.sleep(1.0)
        for i in range(6):
            if i % 2:
                self.pad.left_joystick(200, 0)
            else:
                self.pad.reset()
            self.pad.update()
            time.sleep(0.25)
        self.pad.reset()
        self.pad.update()
        time.sleep(0.2)

    def apply(self, xinput: dict[str, int]) -> None:
        w = xinput["wButtons"]
        changed = w ^ self.mask
        if changed:
            for bit, button in self._buttons.items():
                if changed & (1 << bit):
                    if w & (1 << bit):
                        self.pad.press_button(button)
                    else:
                        self.pad.release_button(button)
            self.mask = w
        self.pad.left_joystick(xinput["sThumbLX"], xinput["sThumbLY"])
        self.pad.right_joystick(xinput["sThumbRX"], xinput["sThumbRY"])
        self.pad.left_trigger(xinput["bLeftTrigger"])
        self.pad.right_trigger(xinput["bRightTrigger"])
        self.pad.update()

    def reset(self) -> None:
        self.pad.reset()
        self.pad.update()
        self.mask = 0

    def on_rumble(self, callback: Callable[[int, int], None]) -> None:
        # ViGEm calls back on its own thread with (client, target, large_motor, small_motor, led, user).
        self.pad.register_notification(
            callback_function=lambda _c, _t, large, small, _led, _user: callback(int(large), int(small))
        )

    def close(self) -> None:
        try:
            self.pad.unregister_notification()
        except Exception:  # not registered, or ViGEm already gone
            pass
        self.reset()
        self.pad = None  # vgamepad removes the target when the object goes away
