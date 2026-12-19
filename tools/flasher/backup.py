"""Cancellable NOR backup engine with SHA-256 manifest and partial-file cleanup."""

from __future__ import annotations

import hashlib
import json
import re
import os
from uuid import uuid4
from .usb_ids import FLASH_SIZE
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
    if start_offset < 0 or length <= 0 or start_offset % 4 != 0 or length % 4 != 0:
        raise ValueError("start_offset and length must be 4-byte aligned with length > 0.")

    if start_offset + length > FLASH_SIZE or chunk_size <= 0 or chunk_size % 4:
        raise ValueError("Invalid NOR bounds or chunk size.")
    if not re.fullmatch("[a-zA-Z0-9_-]{1,48}", region_name):
        raise ValueError("Invalid region name.")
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
                data = client.flash_read_fast32(
                    start_offset + written,
                    to_read,
                    cancel_event=cancel_event,
                )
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


def verify_backup(bin_path: str | Path, manifest_path: str | Path | None = None) -> dict:
    """Verify backup binary size and SHA-256 against its .manifest.json."""
    bpath = Path(bin_path)
    mpath = Path(manifest_path) if manifest_path is not None else bpath.with_suffix(".manifest.json")
    errors: list[str] = []

    if not mpath.exists():
        return {"valid": False, "errors": [f"Manifest not found: {mpath}"]}
    manifest = json.loads(mpath.read_text(encoding="utf-8"))
    if not bpath.exists():
        return {"valid": False, "errors": [f"Backup file not found: {bpath}"], "manifest": manifest}

    actual_size = bpath.stat().st_size
    expected_size = int(manifest["length"])
    if actual_size != expected_size:
        errors.append(f"Size mismatch: actual {actual_size} != expected {expected_size}.")

    digest = hashlib.sha256(bpath.read_bytes()).hexdigest()
    expected_sha = str(manifest["sha256"]).lower()
    if digest != expected_sha:
        errors.append(f"SHA-256 mismatch: actual {digest} != expected {expected_sha}.")

    return {
        "valid": len(errors) == 0,
        "file": str(bpath),
        "manifest": str(mpath),
        "size": actual_size,
        "sha256": digest,
        "errors": errors,
    }
