"""Versioned firmware manifest generator and SHA-256 verifier."""

from __future__ import annotations

import hashlib
import json
from datetime import datetime, timezone
from pathlib import Path
from typing import Any

MANIFEST_SCHEMA_VERSION = 1


def _sha256_file(path: Path) -> tuple[int, str]:
    hasher = hashlib.sha256()
    size = 0
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(65536), b""):
            hasher.update(chunk)
            size += len(chunk)
    return size, hasher.hexdigest()


def generate_manifest(
    artifacts: list[dict[str, Any]],
    *,
    version: str = "1.0.0",
    hardware_constraints: dict[str, Any] | None = None,
) -> dict[str, Any]:
    """Create a versioned manifest dict from artifact descriptors or file paths."""
    resolved_artifacts: list[dict[str, Any]] = []
    for item in artifacts:
        entry = dict(item)
        if "file_path" in entry and ("sha256" not in entry or "size" not in entry):
            fpath = Path(entry.pop("file_path"))
            size, digest = _sha256_file(fpath)
            entry.setdefault("path", fpath.name)
            entry["size"] = size
            entry["sha256"] = digest
        for req in ("path", "size", "sha256", "target_slot"):
            if req not in entry:
                raise ValueError(f"Artifact entry missing required field '{req}'.")
        entry["sha256"] = str(entry["sha256"]).lower()
        resolved_artifacts.append(entry)

    return {
        "schema_version": MANIFEST_SCHEMA_VERSION,
        "version": version,
        "created_at": datetime.now(timezone.utc).isoformat(),
        "hardware_constraints": hardware_constraints
        or {
            "soc": "MIMXRT1061",
            "digprog": "0x006C0000",
            "blocked_serial_prefixes": ["91", "92", "93", "94"],
            "jedec_ids": ["0x17C8", "0x17EF"],
        },
        "artifacts": resolved_artifacts,
    }


def write_manifest(manifest_path: str | Path, manifest: dict[str, Any]) -> Path:
    path = Path(manifest_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    return path


def verify_manifest(
    manifest_path: str | Path,
    *,
    target_path: str | Path | None = None,
) -> dict[str, Any]:
    """Verify every artifact listed in a manifest (or a single backup-style manifest)."""
    mpath = Path(manifest_path)
    if not mpath.exists():
        return {"valid": False, "errors": [f"Manifest not found: {mpath}"], "checked": 0}

    errors: list[str] = []
    checked = 0
    try:
        data = json.loads(mpath.read_text(encoding="utf-8"))
        if not isinstance(data, dict) or type(data.get("schema_version")) is not int or data["schema_version"] != MANIFEST_SCHEMA_VERSION:
            raise ValueError("Unsupported manifest schema.")
        backup = "artifacts" not in data
        if backup:
            from flasher.backup import verify_backup
            name = data["file"]
            if not isinstance(name, str) or Path(name).name != name:
                raise ValueError("Invalid backup filename.")
            result = verify_backup(target_path if target_path is not None else mpath.parent / name, mpath)
            return {**result, "checked": int("sha256" in result)}
        artifacts = data["artifacts"]
        if not isinstance(artifacts, list) or not artifacts or (target_path is not None and len(artifacts) != 1):
            raise ValueError("Missing or ambiguous target.")
        seen = set()
        for item in artifacts:
            if not isinstance(item, dict):
                raise ValueError("Invalid artifact.")
            name = item["path"]
            length = item["size"]
            if not isinstance(name, str) or not name or Path(name).name != name or name in seen or name in {".", ".."}:
                raise ValueError("Unsafe or duplicate artifact path.")
            seen.add(name)
            if type(length) is not int or length <= 0:
                raise ValueError("Invalid artifact size.")
            if item["target_slot"] not in ("app_a", "app_b", "dtcm_ram"):
                raise ValueError("Unknown target slot.")
            fpath = Path(target_path) if target_path is not None else mpath.parent / name
            if fpath.is_symlink() or not fpath.is_file():
                raise ValueError("Missing or linked artifact.")
            size, digest = _sha256_file(fpath)
            checked += 1
            if size != length or digest != str(item["sha256"]).lower():
                errors.append(f"{name}: size or SHA-256 mismatch.")
    except (OSError, KeyError, ValueError, RecursionError) as exc:
        errors.append(str(exc))
    return {"valid": not errors, "checked": checked, "errors": errors}
