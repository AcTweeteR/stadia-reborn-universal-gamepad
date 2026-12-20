# SPDX-License-Identifier: MIT
"""Local-only SHA-256-verified patcher for user-supplied Gotham 316382 and Bruce PVT images.

Never redistributes Google firmware; verifies exact input SHA-256 and original bytes before writing.
"""

from __future__ import annotations

import hashlib
import struct
from dataclasses import dataclass
from pathlib import Path

# Verified upstream SHA-256 digests (from audit_fw.md).
GOTHAM_316382_SHA256 = "4545a7bcc889b911f19409ae363586806922c1423ca519ccdb44c595c1d9c261"
BRUCE_PVT_SHA256 = "466ddd2dbcd8d1a66e2826f25849a6e5e45d9bb7e696e3fe0d500af56a5507a3"

# Verified Gotham 316382 offsets (nobodon1956/StadiaRemote MIT, audit_fw.md §5).
GOTHAM_EP83_BINTERVAL_OFFSETS = (0x301B2C, 0x301BA4, 0x301C70)  # 6 -> 4 (1000 Hz)
GOTHAM_KVS_HID_POLL_MS = 0x2C5048 + 8  # u32 LE: 4 -> 1
GOTHAM_SET_POLL_PERIOD = 0x0A50C6  # Thumb: 6B 00 (lsls r3,r5,#1) -> 2B 00 (#0)
GOTHAM_KVS_YETI_GAME_POLL_MS = 0x2C5068 + 8  # u32 LE: -> 4 (250 Hz) or 8 (wired-only)
GOTHAM_KVS_SUPPORT_NO_BAT = 0x2C5628 + 8  # u32 LE: 0 -> 1

# Verified Bruce PVT offset (audit_fw.md §3 & §4).
BRUCE_BLE_RUMBLE_FIX_OFFSET = 0xCB28C  # 0x0A -> 0x0E


class PatchError(RuntimeError):
    """Raised on SHA-256 mismatch, bounds error, or unexpected original bytes."""


@dataclass(frozen=True)
class PatchResult:
    target: str
    input_sha256: str
    output_sha256: str
    applied: list[str]
    skipped: list[str]
    data: bytes


def _verify_sha256(data: bytes, expected_hex: str, label: str) -> str:
    actual = hashlib.sha256(data).hexdigest()
    if actual.lower() != expected_hex.lower():
        raise PatchError(
            f"SHA-256 mismatch for {label}: got {actual}, expected {expected_hex}."
        )
    return actual


def _patch_bytes(buf: bytearray, offset: int, expected: bytes, replacement: bytes, label: str) -> None:
    if len(expected) != len(replacement):
        raise PatchError(f"Patch length mismatch for {label}.")
    end = offset + len(expected)
    if offset < 0 or end > len(buf):
        raise PatchError(f"Patch {label} at 0x{offset:X} exceeds image size ({len(buf)} bytes).")
    current = bytes(buf[offset:end])
    if current != expected:
        raise PatchError(
            f"Unexpected original bytes at {label} (0x{offset:X}): got {current.hex()}, expected {expected.hex()}."
        )
    buf[offset:end] = replacement


def _patch_u32(buf: bytearray, offset: int, expected: int, value: int, label: str) -> None:
    _patch_bytes(buf, offset, struct.pack("<I", expected), struct.pack("<I", value), label)


def _try_patch_inline_kvs_u32(
    buf: bytearray,
    key: str,
    expected_old: int,
    new_val: int,
) -> str | None:
    """Patch a uniquely located inline null-terminated KVS key followed by expected_old u32 LE."""
    needle = key.encode("ascii") + b"\x00"
    old_le = struct.pack("<I", expected_old)
    matches: list[int] = []
    pos = 0
    while True:
        idx = buf.find(needle, pos)
        if idx < 0:
            break
        # Accept aligned u32 value slot within 32 bytes of key start (common inline table layout).
        val_search_start = idx + len(needle)
        val_search_end = min(len(buf) - 4, idx + 32)
        for voff in range(val_search_start, val_search_end + 1):
            if voff % 4 == 0 and buf[voff : voff + 4] == old_le:
                matches.append(voff)
                break
        pos = idx + 1
    if len(matches) != 1:
        return None
    voff = matches[0]
    buf[voff : voff + 4] = struct.pack("<I", new_val)
    return f"kvs:{key}@0x{voff:X}:{expected_old}->{new_val}"


def patch_gotham_316382(
    data: bytes,
    *,
    wired_only: bool = False,
    stick_dz_milli: int = 3500,
    stick_end_dz_milli: int = 1500,
    trigger_dz_milli: int = 2000,
    trigger_pull_dz_milli: int = 2000,
    support_no_bat: bool = False,
) -> PatchResult:
    """Patch verified stock Gotham 316382 (Slot B) for 1000 Hz USB + 250 Hz Wi-Fi."""
    in_sha = _verify_sha256(data, GOTHAM_316382_SHA256, "gotham_316382")
    buf = bytearray(data)
    applied: list[str] = []
    skipped: list[str] = []

    for off in GOTHAM_EP83_BINTERVAL_OFFSETS:
        _patch_bytes(buf, off, b"\x06", b"\x04", f"ep83_bInterval@0x{off:X}")
        applied.append(f"ep83_bInterval@0x{off:X}:6->4")

    _patch_u32(buf, GOTHAM_KVS_HID_POLL_MS, 4, 1, "HidPollMs")
    applied.append(f"HidPollMs@0x{GOTHAM_KVS_HID_POLL_MS:X}:4->1")

    if wired_only:
        _patch_u32(buf, GOTHAM_KVS_YETI_GAME_POLL_MS, 8, 8, "YetiGamePollMs(wired_only)")
        skipped.append("wifi_250hz_skipped(wired_only=True)")
    else:
        _patch_bytes(buf, GOTHAM_SET_POLL_PERIOD, b"\x6b\x00", b"\x2b\x00", "set_poll_period")
        applied.append(f"set_poll_period@0x{GOTHAM_SET_POLL_PERIOD:X}:6b00->2b00")
        _patch_u32(buf, GOTHAM_KVS_YETI_GAME_POLL_MS, 8, 4, "YetiGamePollMs")
        applied.append(f"YetiGamePollMs@0x{GOTHAM_KVS_YETI_GAME_POLL_MS:X}:8->4")

    if support_no_bat:
        _patch_u32(buf, GOTHAM_KVS_SUPPORT_NO_BAT, 0, 1, "SupportNoBat")
        applied.append(f"SupportNoBat@0x{GOTHAM_KVS_SUPPORT_NO_BAT:X}:0->1")

    # Apply KVS deadzones only when uniquely matched by exact key name + stock value.
    for key, old_val, new_val in (
        ("JoyMidDzMilli", 12500, stick_dz_milli),
        ("JoyEndDzMilli", 5000, stick_end_dz_milli),
        ("TrRestDzMilli", 10000, trigger_dz_milli),
        ("TrPullDzMilli", 5000, trigger_pull_dz_milli),
    ):
        hit = _try_patch_inline_kvs_u32(buf, key, old_val, new_val)
        if hit:
            applied.append(hit)
        else:
            skipped.append(f"kvs:{key}(out_of_line_or_not_found)")

    # shortcut: YetiMenuPollMs offset is not published in audit_fw.md; add once confirmed on stock 316382 dump.
    out = bytes(buf)
    return PatchResult(
        target="gotham_316382",
        input_sha256=in_sha,
        output_sha256=hashlib.sha256(out).hexdigest(),
        applied=applied,
        skipped=skipped,
        data=out,
    )


def patch_bruce_pvt(
    data: bytes,
    *,
    stick_dz_milli: int = 6000,
    stick_end_dz_milli: int = 2000,
    trigger_dz_milli: int = 2500,
    trigger_pull_dz_milli: int = 2000,
    support_no_bat: bool = False,
) -> PatchResult:
    """Patch verified stock bruce_pvt_a_prod_signed.bin (BLE rumble fix + safe KVS)."""
    in_sha = _verify_sha256(data, BRUCE_PVT_SHA256, "bruce_pvt_a_prod_signed")
    buf = bytearray(data)
    applied: list[str] = []
    skipped: list[str] = []

    _patch_bytes(buf, BRUCE_BLE_RUMBLE_FIX_OFFSET, b"\x0a", b"\x0e", "ble_rumble_fix")
    applied.append(f"ble_rumble_fix@0x{BRUCE_BLE_RUMBLE_FIX_OFFSET:X}:0a->0e")

    kvs_entries: list[tuple[str, int, int]] = [
        ("JoyMidDzMilli", 12500, stick_dz_milli),
        ("JoyEndDzMilli", 5000, stick_end_dz_milli),
        ("TrRestDzMilli", 10000, trigger_dz_milli),
        ("TrPullDzMilli", 5000, trigger_pull_dz_milli),
    ]
    if support_no_bat:
        kvs_entries.append(("SupportNoBat", 0, 1))

    for key, old_val, new_val in kvs_entries:
        hit = _try_patch_inline_kvs_u32(buf, key, old_val, new_val)
        if hit:
            applied.append(hit)
        else:
            skipped.append(f"kvs:{key}(out_of_line_or_not_found)")

    out = bytes(buf)
    return PatchResult(
        target="bruce_pvt",
        input_sha256=in_sha,
        output_sha256=hashlib.sha256(out).hexdigest(),
        applied=applied,
        skipped=skipped,
        data=out,
    )


def patch_stock_file(
    input_path: str | Path,
    output_path: str | Path,
    target: str,
    **kwargs,
) -> PatchResult:
    raw = Path(input_path).read_bytes()
    if target == "gotham_316382":
        result = patch_gotham_316382(raw, **kwargs)
    elif target == "bruce_pvt":
        result = patch_bruce_pvt(raw, **kwargs)
    else:
        raise ValueError(f"Unknown stock patch target '{target}'. Use 'gotham_316382' or 'bruce_pvt'.")
    out_path = Path(output_path)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with out_path.open("xb") as output:
        output.write(result.data)
    return result
