#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Reproducible release packager for Stadia Universal Firmware (SUF) (MIT).

Packages only legally redistributable MIT open-source artifacts compiled from
SUF sources + MIT TinyUSB (zero Google/Broadcom blobs, zero GPL-3.0 binaries).
"""
from __future__ import annotations

import hashlib
import json
import re
import importlib.util
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def _load_manifest_mod():
    spec = importlib.util.spec_from_file_location(
        "suf_manifest", ROOT / "tools/firmware-builder/manifest.py"
    )
    mod = importlib.util.module_from_spec(spec)
    assert spec and spec.loader
    spec.loader.exec_module(mod)
    return mod


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def release_date(root: Path, version: str, sources) -> str:
    """Get the firmware timestamp from Git, or reproduce an unmodified source archive."""
    if (root / ".git").exists():
        return subprocess.check_output(
            ["git", "log", "-1", "--format=%cI", "--", "firmware", "third_party/tinyusb"],
            cwd=root, text=True).strip()
    path = root / "releases" / f"v{version}" / "manifest.json"
    previous = json.loads(path.read_text(encoding="utf-8"))
    actual = {name: sha256_file(src) for src, name, _, _ in sources}
    expected = {a["path"]: a["sha256"] for a in previous["artifacts"]}
    if (previous.get("version") != version or actual != expected or not previous.get("created_at")
            or previous.get("installation_allowed") is not False
            or previous.get("hardware_certified") is not False):
        raise ValueError("The rebuilt archive differs from its manifest. Original files preserved.")
    return previous["created_at"]


def build_release(version: str = "0.8.0-alpha") -> Path:
    if not re.fullmatch(r"[0-9]+[.][0-9]+[.][0-9]+-alpha(?:[.]audit[0-9]+)?", version):
        raise ValueError("Use an experimental audit identifier")

    header = (ROOT / "firmware/core/suf_types.h").read_text()
    components = [int(re.search(rf"^#define SUF_FW_VERSION_{k} +([0-9]+)u$", header, re.M)[1])
                  for k in ("MAJOR", "MINOR", "PATCH")]
    if version.split("-")[0] != ".".join(map(str, components)):
        raise ValueError("Release version disagrees with the firmware header")

    subprocess.run(
        ["make", "-B", "-C", str(ROOT / "firmware"), "all", "integ", "minimal", "verify-layout"],
        check=True,
    )

    subprocess.run(
        [sys.executable, str(ROOT / "tools/diagnostics/arm_linkage_audit.py"), "--check"],
        cwd=ROOT, check=True,
    )

    rel_dir = ROOT / "releases" / f"v{version}"
    rel_dir.mkdir(parents=True, exist_ok=True)

    artifacts_src = [
        (ROOT / "firmware/build/suf-xip.bin", "suf-xip.bin", "app_a", "default"),
        (ROOT / "firmware/build/suf-ram.bin", "suf-ram.bin", "dtcm_ram", "default"),
        (ROOT / "firmware/build/suf-xip-integ.bin", "suf-xip-integ.bin", "app_a", "integration"),
        (ROOT / "firmware/build/suf-ram-integ.bin", "suf-ram-integ.bin", "dtcm_ram", "integration"),
        (ROOT / "firmware/build/suf-xip-minimal.bin", "suf-xip-minimal.bin", "app_a", "minimal_usb"),
        (ROOT / "firmware/build/suf-ram-minimal.bin", "suf-ram-minimal.bin", "dtcm_ram", "minimal_usb"),
    ]

    timestamp = release_date(ROOT, version, artifacts_src)
    manifest_entries = []
    sha_lines = []
    for src, name, slot, variant in artifacts_src:
        dst = rel_dir / name
        shutil.copy2(src, dst)
        digest = sha256_file(dst)
        sha_lines.append(f"{digest}  {name}")
        manifest_entries.append({"file_path": str(dst), "target_slot": slot, "variant": variant})

    manifest_mod = _load_manifest_mod()
    manifest = manifest_mod.generate_manifest(
        artifacts=manifest_entries,
        version=version,
    )
    manifest["created_at"] = timestamp
    manifest["installation_allowed"] = False
    manifest["release_channel"] = "alpha"
    manifest["hardware_certified"] = False
    manifest["license"] = "MIT"
    manifest["proprietary_blobs_included"] = False
    manifest_path = manifest_mod.write_manifest(rel_dir / "manifest.json", manifest)

    # Also include manifest.json in SHA256SUMS.txt
    sha_lines.append(f"{sha256_file(manifest_path)}  manifest.json")
    (rel_dir / "SHA256SUMS.txt").write_text("\n".join(sha_lines) + "\n", encoding="utf-8")

    # Self-verify manifest
    res = manifest_mod.verify_manifest(manifest_path)
    if not res["valid"]:
        raise RuntimeError(f"Release manifest self-verification failed: {res['errors']}")

    print(f"Packaged SUF v{version} into {rel_dir} ({res['checked']} verified firmware artifacts):")
    for line in sha_lines:
        print(f"  {line}")
    return rel_dir


if __name__ == "__main__":
    ver = sys.argv[1] if len(sys.argv) > 1 else "0.8.0-alpha"
    build_release(ver)
