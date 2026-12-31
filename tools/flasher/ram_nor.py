# SPDX-License-Identifier: MIT
"""Guided RAM-only boot (ROMC + DTCM) and read-only NOR backup over Vendor HID 0xF9."""

from __future__ import annotations

import hashlib
import importlib.util
import json
import os
import struct
import subprocess
import sys
import time
from datetime import datetime, timezone
from pathlib import Path
from typing import Any, Callable

from .safety import inspect_firmware_image
from .sdp import SdpClient, SdpError
from .transport import HidTransport, _import_hid
from .usb_ids import (
    APP_A_ADDR,
    APP_A_SIZE,
    DTCM_BASE,
    EXPECTED_DIGPROG_VALUE,
    FLASH_BASE,
    PID_NXP_SDP,
    USB_ANALOG_DIGPROG,
    VID_NXP_SDP,
)

REPO_ROOT = Path(__file__).resolve().parents[2]
VENDOR_USAGE_PAGE = 0xFF53
REPORT_REBOOT = 0xF7
REBOOT_SDP_RECOVERY = 0x03
REPORT_NOR_READ = 0xF9
REPORT_NOR_ERASE_4K = 0xFA
REPORT_NOR_PROG_PAGE = 0xFB
NOR_ERASE_MAGIC = 0x4552
NOR_PROG_MAGIC = 0x5047
SLOT_A_OFF = APP_A_ADDR - FLASH_BASE
SLOT_A_END = SLOT_A_OFF + APP_A_SIZE

NOR_SLICES: dict[str, tuple[int, int]] = {
    "low_256k": (0x000000, 256 * 1024),
    "bootloader_a_128k": (0x800000, 128 * 1024),
    "app_a_1m": (0x040000, 1024 * 1024),
}


def find_suf_vendor_device() -> dict[str, Any] | None:
    """Return the first connected SUF Vendor HID (0xFF53) interface descriptor, if any."""
    hid = _import_hid()
    for info in hid.enumerate():
        if int(info.get("usage_page", 0)) == VENDOR_USAGE_PAGE:
            return info
    return None


def find_overrun_helper(repo_root: Path = REPO_ROOT) -> tuple[Path, Path] | None:
    """Locate an external user-installed nxp-sdp-overrun helper (GPL-3.0-only, subprocess)."""
    base = repo_root / "third_party" / "nxp-sdp-overrun"
    script = base / "main.py"
    if not script.is_file():
        return None
    for cand in (base / ".venv" / "bin" / "python", base / ".venv" / "Scripts" / "python.exe"):
        if cand.is_file():
            return cand, script
    return Path(sys.executable), script


def run_romc_unlock(overrun: tuple[Path, Path] | None = None) -> dict[str, Any]:
    """Run temporary single-boot RAM ROMC unlock (never --permanent, zero eFuses touched)."""
    pair = overrun or find_overrun_helper()
    if pair is None:
        raise RuntimeError(
            "External helper nxp-sdp-overrun not found in third_party/nxp-sdp-overrun/main.py."
        )
    py_exe, script = pair
    env = dict(os.environ)
    if sys.platform == "darwin" and Path("/opt/homebrew/lib").is_dir():
        cur = env.get("DYLD_LIBRARY_PATH", "")
        env["DYLD_LIBRARY_PATH"] = f"/opt/homebrew/lib:{cur}" if cur else "/opt/homebrew/lib"
    proc = subprocess.run(
        [str(py_exe), str(script)],
        capture_output=True,
        text=True,
        timeout=20,
        env=env,
    )
    if proc.returncode != 0:
        detail = (proc.stderr or proc.stdout).strip().splitlines()
        msg = detail[-1] if detail else f"exit code {proc.returncode}"
        raise RuntimeError(f"Temporary ROMC unlock failed: {msg}")
    return {"status": "ok", "mode": "temporary_romc", "efuse_touched": False}


def boot_suf_ram(
    image_path: Path,
    *,
    auto_romc: bool = True,
    wait_s: float = 2.5,
) -> dict[str, Any]:
    """Load a verified SUF DTCM RAM image via SDP (zero flash writes, zero eFuse changes)."""
    if not image_path.is_file():
        raise FileNotFoundError(f"RAM firmware image not found: {image_path}")
    payload = image_path.read_bytes()
    if not payload or len(payload) > 120 * 1024:
        raise ValueError(f"Invalid DTCM RAM image size: {len(payload)} bytes.")

    romc_ran = False
    tx = HidTransport(VID_NXP_SDP, PID_NXP_SDP)
    tx.open()
    try:
        sdp = SdpClient(tx, allow_ram_exec=True)
        hab = sdp.hab_status()
    finally:
        tx.close()

    if hab == "CLOSED":
        if not auto_romc:
            raise SdpError("HAB is CLOSED; temporary ROMC unlock is required before RAM boot.")
        run_romc_unlock()
        romc_ran = True

    tx = HidTransport(VID_NXP_SDP, PID_NXP_SDP)
    tx.open()
    try:
        sdp = SdpClient(tx, allow_ram_exec=True)
        hab = sdp.hab_status()
        if hab != "OPEN":
            raise SdpError(f"Expected HAB OPEN after ROMC, got {hab}.")
        digprog = struct.unpack("<I", sdp.read_register(USB_ANALOG_DIGPROG, 4))[0]
        if digprog != EXPECTED_DIGPROG_VALUE:
            raise SdpError(
                f"Unexpected SoC DIGPROG 0x{digprog:08X} (expected 0x{EXPECTED_DIGPROG_VALUE:08X})."
            )
        sdp.write_file(DTCM_BASE, payload)
        sdp.jump_address(DTCM_BASE + 0x400)
    finally:
        tx.close()

    deadline = time.monotonic() + max(wait_s, 1.0)
    vendor_dev = None
    while time.monotonic() < deadline:
        vendor_dev = find_suf_vendor_device()
        if vendor_dev is not None:
            break
        time.sleep(0.2)

    if vendor_dev is None:
        raise RuntimeError("SUF RAM firmware booted but Vendor HID 0xFF53 did not enumerate in time.")

    return {
        "status": "ok",
        "volatile_ram": True,
        "efuse_touched": False,
        "flash_written": False,
        "romc_ran": romc_ran,
        "digprog": f"0x{digprog:08X}",
        "image": image_path.name,
        "image_size": len(payload),
        "vid_pid": f"{int(vendor_dev['vendor_id']):04X}:{int(vendor_dev['product_id']):04X}",
        "product": str(vendor_dev.get("product_string") or "SUF"),
    }


def _load_extract_hcd():
    path = REPO_ROOT / "tools" / "firmware-builder" / "extract_hcd.py"
    spec = importlib.util.spec_from_file_location("suf_extract_hcd_ram", path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"Unable to load {path}")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def backup_nor_via_ram(
    out_dir: Path,
    *,
    slices: tuple[str, ...] = ("low_256k", "bootloader_a_128k", "app_a_1m"),
    extract_hcd_path: Path | None = None,
    progress_cb: Callable[[str, int, int], None] | None = None,
) -> dict[str, Any]:
    """Read NOR flash slices via Vendor HID 0xF9 into private 0o600 files + SHA-256 manifest."""
    for name in slices:
        if name not in NOR_SLICES:
            raise ValueError(f"Unknown NOR slice {name!r}.")

    vendor_dev = find_suf_vendor_device()
    if vendor_dev is None:
        raise RuntimeError("SUF RAM firmware (Vendor HID 0xFF53) is not connected.")

    ts = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    session_dir = out_dir / f"nor_backup_{ts}"
    session_dir.mkdir(parents=True, exist_ok=True)
    try:
        os.chmod(session_dir, 0o700)
    except OSError:
        pass

    hid = _import_hid()
    dev = hid.device()
    dev.open_path(vendor_dev["path"])

    def _read_range(label: str, start_off: int, length: int) -> bytes:
        buf = bytearray()
        off = start_off
        end = start_off + length
        while off < end:
            chunk = min(56, end - off)
            req = struct.pack("<BBIB", REPORT_NOR_READ, 0x00, off, chunk) + b"\x00" * 57
            dev.write(req)
            resp = bytes(dev.read(64, 2000))
            if len(resp) < 4 + chunk or resp[0] != REPORT_NOR_READ or resp[1] != 0:
                status = resp[1] if len(resp) > 1 else None
                raise RuntimeError(f"NOR read failed at 0x{off:06X} (len={len(resp)}, status={status}).")
            buf.extend(resp[4 : 4 + chunk])
            off += chunk
            if progress_cb is not None:
                progress_cb(label, off - start_off, length)
        return bytes(buf)

    manifest: dict[str, Any] = {
        "created_at": datetime.now(timezone.utc).isoformat(),
        "private_warning": "PRIVATE HARDWARE DUMP — DO NOT SHARE OR COMMIT TO GIT.",
        "files": {},
    }
    fcb_magic_ok = None
    ivt_magic_ok = None
    try:
        for name in slices:
            off, length = NOR_SLICES[name]
            data = _read_range(name, off, length)
            if name == "low_256k":
                fcb_magic_ok = data[:4] == b"FCFB"
                ivt_magic_ok = data[0x1000:0x1004] == b"\xd1\x00\x20\x41"
            bin_path = session_dir / f"{name}.bin"
            fd = os.open(bin_path, os.O_CREAT | os.O_WRONLY | os.O_TRUNC, 0o600)
            with os.fdopen(fd, "wb") as fh:
                fh.write(data)
            manifest["files"][f"{name}.bin"] = {
                "offset": f"0x{off:06X}",
                "size": len(data),
                "sha256": hashlib.sha256(data).hexdigest(),
            }
    finally:
        dev.close()

    hcd_info: dict[str, Any] | None = None
    app_a_file = session_dir / "app_a_1m.bin"
    if extract_hcd_path is not None and app_a_file.is_file():
        extract_hcd = _load_extract_hcd()
        extract_hcd_path.parent.mkdir(parents=True, exist_ok=True)
        res = extract_hcd.extract_hcd_to_files(app_a_file, out_hcd=extract_hcd_path)
        hcd_info = {
            "path": str(extract_hcd_path),
            "size": res.size,
            "command_count": res.command_count,
            "sha256": res.sha256,
        }

    manifest_path = session_dir / "manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

    return {
        "status": "ok",
        "backup_dir": str(session_dir),
        "manifest": str(manifest_path),
        "fcb_magic_ok": fcb_magic_ok,
        "ivt_magic_ok": ivt_magic_ok,
        "files": manifest["files"],
        "hcd": hcd_info,
    }


def reboot_to_sdp_via_hid(*, wait_s: float = 4.0) -> bool:
    """Ask a running SUF firmware (0xFF53) to jump cleanly into NXP BootROM SDP (1FC9:0135)."""
    vendor_dev = find_suf_vendor_device()
    if vendor_dev is None:
        return False
    hid = _import_hid()
    dev = hid.device()
    dev.open_path(vendor_dev["path"])
    try:
        req = struct.pack("<BB", REPORT_REBOOT, REBOOT_SDP_RECOVERY) + b"\x00" * 62
        dev.write(req)
        try:
            dev.read(64, 150)
        except Exception:
            pass
    finally:
        dev.close()

    deadline = time.monotonic() + max(wait_s, 0.5)
    while time.monotonic() < deadline:
        if hid.enumerate(VID_NXP_SDP, PID_NXP_SDP):
            return True
        time.sleep(0.15)
    return False


def flash_slot_a_via_ram(
    image_path: Path,
    *,
    progress_cb: Callable[[str, int, int], None] | None = None,
) -> dict[str, Any]:
    """Erase, program, and SHA-256 verify Application Slot A (0x040000..0x7FFFFF) via RAM HID.

    Protected regions (0x000000..0x03FFFF FCB/KVS, 0x800000..0x83FFFF Bootloader A/B,
    0x840000..0xFFFFFF Slot B) are never touched and are additionally locked in firmware C code.
    """
    if not image_path.is_file():
        raise FileNotFoundError(f"XIP firmware image not found: {image_path}")
    payload = image_path.read_bytes()
    info = inspect_firmware_image(payload)
    if info.target_slot != "app_a" or not info.size_ok or info.errors:
        raise ValueError(
            f"Refusing to flash {image_path.name}: slot={info.target_slot}, "
            f"size_ok={info.size_ok}, errors={info.errors}"
        )

    pad_len = (-len(payload)) % 256
    padded = payload + (b"\xff" * pad_len)
    erase_len = (len(padded) + 4095) & ~4095
    if SLOT_A_OFF + erase_len > SLOT_A_END:
        raise ValueError(f"Erase length {erase_len} exceeds Slot A bounds.")

    vendor_dev = find_suf_vendor_device()
    if vendor_dev is None:
        raise RuntimeError("SUF RAM firmware (Vendor HID 0xFF53) is not connected.")

    hid = _import_hid()
    dev = hid.device()
    dev.open_path(vendor_dev["path"])
    try:
        # 1. Erase 4 KiB sectors in Slot A only.
        total_sectors = erase_len // 4096
        for idx in range(total_sectors):
            off = SLOT_A_OFF + idx * 4096
            req = struct.pack("<BBIH", REPORT_NOR_ERASE_4K, 0x01, off, NOR_ERASE_MAGIC) + b"\x00" * 56
            dev.write(req)
            resp = bytes(dev.read(64, 4000))
            if len(resp) < 2 or resp[0] != REPORT_NOR_ERASE_4K or resp[1] != 0:
                status = resp[1] if len(resp) > 1 else None
                raise RuntimeError(f"NOR erase failed at 0x{off:06X} (len={len(resp)}, status={status}).")
            if progress_cb is not None:
                progress_cb("erase", idx + 1, total_sectors)

        # 2. Stage and program 256 B pages.
        total_pages = len(padded) // 256
        for pidx in range(total_pages):
            page = padded[pidx * 256 : (pidx + 1) * 256]
            pos = 0
            while pos < 256:
                clen = min(56, 256 - pos)
                req = (
                    struct.pack("<BBBB", REPORT_NOR_PROG_PAGE, 0x00, pos, clen)
                    + page[pos : pos + clen]
                    + b"\x00" * (60 - clen)
                )
                dev.write(req)
                resp = bytes(dev.read(64, 2000))
                if len(resp) < 2 or resp[0] != REPORT_NOR_PROG_PAGE or resp[1] != 0:
                    status = resp[1] if len(resp) > 1 else None
                    raise RuntimeError(
                        f"NOR stage failed at page {pidx} +{pos} (len={len(resp)}, status={status})."
                    )
                pos += clen

            off = SLOT_A_OFF + pidx * 256
            req = struct.pack("<BBIH", REPORT_NOR_PROG_PAGE, 0x01, off, NOR_PROG_MAGIC) + b"\x00" * 56
            dev.write(req)
            resp = bytes(dev.read(64, 4000))
            if len(resp) < 2 or resp[0] != REPORT_NOR_PROG_PAGE or resp[1] != 0:
                status = resp[1] if len(resp) > 1 else None
                raise RuntimeError(f"NOR program failed at 0x{off:06X} (len={len(resp)}, status={status}).")
            if progress_cb is not None:
                progress_cb("program", pidx + 1, total_pages)

        # 3. Full byte-for-byte SHA-256 readback verification via 0xF9.
        readback = bytearray()
        off = SLOT_A_OFF
        end = SLOT_A_OFF + len(payload)
        while off < end:
            chunk = min(56, end - off)
            req = struct.pack("<BBIB", REPORT_NOR_READ, 0x00, off, chunk) + b"\x00" * 57
            dev.write(req)
            resp = bytes(dev.read(64, 2000))
            if len(resp) < 4 + chunk or resp[0] != REPORT_NOR_READ or resp[1] != 0:
                status = resp[1] if len(resp) > 1 else None
                raise RuntimeError(f"NOR verify read failed at 0x{off:06X} (len={len(resp)}, status={status}).")
            readback.extend(resp[4 : 4 + chunk])
            off += chunk
            if progress_cb is not None:
                progress_cb("verify", off - SLOT_A_OFF, len(payload))
    finally:
        dev.close()

    readback_sha256 = hashlib.sha256(readback).hexdigest()
    if readback_sha256 != info.sha256:
        raise RuntimeError(
            f"NOR readback SHA-256 mismatch! expected={info.sha256}, actual={readback_sha256}"
        )

    return {
        "status": "ok",
        "target_slot": "app_a",
        "offset": f"0x{SLOT_A_OFF:06X}",
        "image": image_path.name,
        "image_size": len(payload),
        "sectors_erased": total_sectors,
        "pages_programmed": total_pages,
        "sha256": info.sha256,
        "readback_verified": True,
    }
