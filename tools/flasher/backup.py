# SPDX-License-Identifier: MIT
"""Cancellable NOR backup engine with SHA-256 manifest and partial-file cleanup."""

from __future__ import annotations

import hashlib
import json
import re
import os
from uuid import uuid4
from .usb_ids import FLASH_SIZE, FLASH_BASE, APP_A_ADDR, APP_A_SIZE, APP_B_ADDR, APP_B_SIZE
from .transport import MockTransport
import threading
from datetime import datetime, timezone
from pathlib import Path
from typing import Callable

from .flashloader import FlashloaderClient
from .safety import mask_serial

PRIVACY_WARNING = (
    "PRIVATE HARDWARE DUMP: Do NOT commit or share. NOR dumps may contain BEE-encrypted "
    "Factory KVS (0x038000), User KVS (0x028000), BT NVRAM (0x030000), serial, and calibration."
)


class BackupCancelledError(RuntimeError):
    """Raised when a backup is cancelled; any partial .bin file is deleted."""


REGIONS = {
    "app_a": (APP_A_ADDR - FLASH_BASE, APP_A_SIZE),
    "app_b": (APP_B_ADDR - FLASH_BASE, APP_B_SIZE),
    "full": (0, FLASH_SIZE),
}


def _validate_region(name, offset, length):
    if (type(offset) is not int or type(length) is not int or offset < 0 or length <= 0
            or offset % 4 or length % 4 or offset + length > FLASH_SIZE):
        raise ValueError("Invalid NOR bounds.")
    if name != "custom" and REGIONS.get(name) != (offset, length):
        raise ValueError("Region must match full extent. Use custom for partial copies.")


def run_backup(
    client: FlashloaderClient,
    start_offset: int,
    length: int,
    out_dir: str | Path,
    region_name: str = "custom",
    *,
    chunk_size: int = 4096,
    cancel_event: threading.Event | None = None,
    progress_cb: Callable[[int, int], None] | None = None,
    serial: str | None = None,
) -> tuple[Path, Path]:
    """Read NOR range into a timestamped .bin + .manifest.json, deleting partials on cancel/error."""
    _validate_region(region_name, start_offset, length)
    if chunk_size <= 0 or chunk_size % 4:
        raise ValueError("Invalid chunk size.")
    simulation = isinstance(getattr(client, "transport", None), MockTransport)
    target_dir = Path(out_dir)
    target_dir.mkdir(parents=True, exist_ok=True)
    ts = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    prefix = "simulation" if simulation else "suf"
    stem = f"{prefix}_backup_{region_name}_{ts}_{uuid4().hex}"
    bin_path = target_dir / f"{stem}.bin"
    manifest_path = target_dir / f"{stem}.manifest.json"

    hasher = hashlib.sha256()
    written = 0
    fd = os.open(bin_path, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
    try:
        with os.fdopen(fd, "wb") as fh:
            while written < length:
                if cancel_event is not None and cancel_event.is_set():
                    raise BackupCancelledError("Backup cancelled by user.")
                to_read = min(chunk_size, length - written)
                if simulation and length > 4096:
                    data = client.read_memory(FLASH_BASE + start_offset + written, to_read)
                else:
                    data = client.flash_read_fast32(start_offset + written, to_read, cancel_event=cancel_event)
                if len(data) != to_read:
                    raise IOError("Incomplete backup transfer.")
                fh.write(data)
                hasher.update(data)
                written += len(data)
                if progress_cb is not None:
                    progress_cb(written, length)
    except InterruptedError as exc:
        bin_path.unlink(missing_ok=True)
        raise BackupCancelledError("Backup cancelled by user.") from exc
    except BaseException:
        bin_path.unlink(missing_ok=True)
        raise

    manifest = {
        "schema_version": 1,
        "simulation": simulation,
        "region": region_name,
        "start_offset": f"0x{start_offset:06X}",
        "length": length,
        "sha256": hasher.hexdigest(),
        "file": bin_path.name,
        "created_at": datetime.now(timezone.utc).isoformat(),
        "serial_masked": mask_serial(serial),
        "privacy_warning": PRIVACY_WARNING,
    }
    try:
        with manifest_path.open("x", encoding="utf-8") as output:
            json.dump(manifest, output, indent=2)
    except BaseException:
        bin_path.unlink(missing_ok=True)
        raise
    return bin_path, manifest_path


def _verify_backup(bin_path: str | Path, manifest_path: str | Path | None = None) -> tuple[dict, dict]:
    """Verify backup binary size and SHA-256 against its .manifest.json."""
    bpath = Path(bin_path)
    mpath = Path(manifest_path) if manifest_path is not None else bpath.with_suffix(".manifest.json")
    result = {"valid": False, "simulation": None, "file": str(bpath), "manifest": str(mpath), "errors": []}
    try:
        if mpath.is_symlink() or not mpath.is_file() or mpath.stat().st_size > 65536:
            raise ValueError("Invalid backup manifest.")
        meta = json.loads(mpath.read_text(encoding="utf-8"))
        if not isinstance(meta, dict) or type(meta.get("schema_version")) is not int or meta["schema_version"] != 1:
            raise ValueError("Unsupported backup schema.")
        if type(meta["simulation"]) is not bool:
            raise ValueError("Missing or invalid simulation flag.")
        result["simulation"] = meta["simulation"]
        prefix = "simulation" if meta["simulation"] else "suf"
        if (bpath.name != meta["file"] or not bpath.name.startswith(f"{prefix}_backup_{meta['region']}_")
                or bpath.suffix != ".bin" or mpath.name != bpath.with_suffix(".manifest.json").name):
            raise ValueError("Backup name, mode or region mismatch.")
        if not re.fullmatch("0x[0-9A-Fa-f]{6}", meta["start_offset"]):
            raise ValueError("Invalid backup offset.")
        _validate_region(meta["region"], int(meta["start_offset"], 16), meta["length"])
        if bpath.is_symlink() or not bpath.is_file() or bpath.stat().st_size != meta["length"]:
            raise ValueError("Backup missing, linked or wrong size.")
        with bpath.open("rb") as source:
            before = os.fstat(source.fileno())
            data = source.read(FLASH_SIZE + 1)
            after = os.fstat(source.fileno())
        if (len(data) != meta["length"] or before.st_mtime_ns != after.st_mtime_ns
                or before.st_ctime_ns != after.st_ctime_ns):
            raise ValueError("Backup changed during verification.")
        digest = hashlib.sha256(data).hexdigest()
        result.update(size=meta["length"], sha256=digest)
        if digest != meta["sha256"]:
            raise ValueError("SHA-256 mismatch.")
        result["valid"] = True
        return result, {
            "region": meta["region"], "identity": (before.st_dev, before.st_ino),
            "serial": meta.get("serial_masked"), "created": meta.get("created_at"),
            "blank": data.count(data[:1]) == len(data),
        }
    except (OSError, KeyError, TypeError, ValueError, RecursionError) as exc:
        result["errors"].append(str(exc))
    return result, {}


def verify_backup(bin_path: str | Path, manifest_path: str | Path | None = None) -> dict:
    return _verify_backup(bin_path, manifest_path)[0]


def compare_backups(first: str | Path, second: str | Path) -> dict:
    """Compare two complete local dumps. Never certify device identity or recovery."""
    result = {"matching": False, "device_identity_verified": False, "installation_allowed": False,
              "errors": []}
    try:
        checked = []
        for path in (first, second):
            report, info = _verify_backup(path)
            if not report["valid"] or report["simulation"] or info["region"] != "full" or info["blank"]:
                raise ValueError("Expected complete, non-empty, non-simulated verified backups.")
            mask = info["serial"]
            if not isinstance(mask, str) or not re.fullmatch(r"[a-zA-Z0-9]{4}[*]{1,60}", mask):
                raise ValueError("Missing or invalid masked serial.")
            created = datetime.fromisoformat(info["created"])
            if created.tzinfo is None or created > datetime.now(timezone.utc):
                raise ValueError("Invalid acquisition time.")
            checked.append((info["identity"], mask, created, report["sha256"]))
        a, b = checked
        if a[0] == b[0] or a[2] == b[2]:
            raise ValueError("Need distinct files and acquisition timestamps.")
        if a[1] != b[1] or a[3] != b[3]:
            raise ValueError("Backup metadata or contents differ.")
        result["matching"] = True
    except (ValueError, TypeError, OSError, OverflowError) as exc:
        result["errors"].append(str(exc))
    return result
