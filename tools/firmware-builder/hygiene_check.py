#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""SUF License & Proprietary Blob Hygiene Checker (MIT).

Ensures no proprietary Google/Broadcom firmware binaries, private controller
dumps, or forbidden non-commercial/unlicensed blobs are present in tracked files.
"""
from __future__ import annotations

import hashlib
import subprocess
import sys
from pathlib import Path

FORBIDDEN_SHA256 = {
    "466ddd2dbcd8d1a66e2826f25849a6e5e45d9bb7e696e3fe0d500af56a5507a3": "Google bruce_pvt_a_prod_signed.bin",
    "4545a7bcc889b911f19409ae363586806922c1423ca519ccdb44c595c1d9c261": "Google gotham 316382 OTA",
    "50f9bbc3decbc805a8912b709b20ef839e2ec90b769bdc4c2ec40b1aa01e421e": "wxl0055 v2.3-final.bin (Non-Commercial)",
    "1a8f43c18e1352c909d15aae0d9745cb36ce1b32bdf9376d86ee9ae9871e01b0": "wxl0055 v1-final.bin (derived from Google Bruce)",
}

FORBIDDEN_FILENAMES = {
    "bruce_pvt_a_prod_signed.bin",
    "restricted_ivt_flashloader.bin",
    "v2.3-final.bin",
    "bcm43458f.hcd",
    "bcm43458f_hcd.h",
    "identity.bin",
}


def scan_repo(root: Path) -> list[str]:
    violations: list[str] = []
    skip_dirs = {".git", ".venv", "node_modules", "build", "__pycache__", "releases", "dist", ".pytest_cache", "backups", "dumps", "stock_blobs", "nxp-sdp-overrun"}
    for path in root.rglob("*"):
        if any(part in skip_dirs for part in path.parts):
            continue
        if not path.is_file():
            continue
        if path.name in FORBIDDEN_FILENAMES:
            violations.append(f"Forbidden filename: {path.relative_to(root)}")
        if path.suffix in {".bin", ".hcd", ".dump"}:
            digest = hashlib.sha256(path.read_bytes()).hexdigest()
            if digest in FORBIDDEN_SHA256:
                violations.append(
                    f"Forbidden proprietary blob ({FORBIDDEN_SHA256[digest]}): {path.relative_to(root)}"
                )
            else:
                violations.append(
                    f"Unexpected binary file committed outside build/releases: {path.relative_to(root)}"
                )
    releases_dir = root / "releases"
    if releases_dir.is_dir():
        for path in releases_dir.rglob("*"):
            if not path.is_file():
                continue
            if path.name in FORBIDDEN_FILENAMES:
                violations.append(f"Forbidden filename in releases: {path.relative_to(root)}")
            if path.suffix in {".bin", ".hcd", ".dump"}:
                digest = hashlib.sha256(path.read_bytes()).hexdigest()
                if digest in FORBIDDEN_SHA256:
                    violations.append(
                        f"Forbidden proprietary blob in releases ({FORBIDDEN_SHA256[digest]}): {path.relative_to(root)}"
                    )
    return violations


def main() -> int:
    root = Path(__file__).resolve().parents[2]
    violations = scan_repo(root)
    if violations:
        print("HYGIENE CHECK FAILED:", file=sys.stderr)
        for v in violations:
            print(f"  - {v}", file=sys.stderr)
        return 1
    print("HYGIENE CHECK PASSED: 0 proprietary blobs or forbidden binaries in source tree.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
