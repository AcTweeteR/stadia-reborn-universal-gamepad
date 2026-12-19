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

    data = json.loads(mpath.read_text(encoding="utf-8"))
    errors: list[str] = []

    # Handle backup manifests ({file, length, sha256}) seamlessly as well as suite manifests ({artifacts: [...]}).
    if "artifacts" not in data and "file" in data and "sha256" in data:
        fpath = Path(target_path) if target_path is not None else mpath.parent / data["file"]
        if not fpath.exists():
            return {"valid": False, "errors": [f"Artifact missing: {fpath}"], "checked": 0}
        size, digest = _sha256_file(fpath)
        expected_size = int(data.get("length", data.get("size", -1)))
        if size != expected_size:
            errors.append(f"{fpath.name}: size {size} != {expected_size}")
        if digest != str(data["sha256"]).lower():
            errors.append(f"{fpath.name}: sha256 {digest} != {str(data['sha256']).lower()}")
        return {"valid": len(errors) == 0, "checked": 1, "errors": errors}

    if data.get("schema_version") != MANIFEST_SCHEMA_VERSION:
        errors.append(f"Unsupported schema_version: {data.get('schema_version')}")

    artifacts = data.get("artifacts", [])
    if not isinstance(artifacts, list) or not artifacts:
        errors.append("Manifest contains no artifacts.")
        return {"valid": False, "checked": 0, "errors": errors}

    checked = 0
    for item in artifacts:
        fpath = Path(target_path) if (target_path is not None and len(artifacts) == 1) else mpath.parent / item["path"]
        if not fpath.exists():
            errors.append(f"Missing artifact: {fpath}")
            continue
        size, digest = _sha256_file(fpath)
        checked += 1
        if size != int(item["size"]):
            errors.append(f"{item['path']}: size {size} != {item['size']}")
        if digest != str(item["sha256"]).lower():
            errors.append(f"{item['path']}: sha256 {digest} != {str(item['sha256']).lower()}")

    return {"valid": len(errors) == 0, "checked": checked, "errors": errors}
