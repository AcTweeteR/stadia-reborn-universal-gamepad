# SPDX-License-Identifier: MIT
"""Local-only SUF firmware builder helpers (zero proprietary blobs committed, MIT)."""

from .extract_hcd import extract_hcd_bytes, extract_hcd_to_files, render_c_header
from .manifest import generate_manifest, verify_manifest, write_manifest
from .stock_patcher import (
    BRUCE_PVT_SHA256,
    GOTHAM_316382_SHA256,
    PatchError,
    patch_bruce_pvt,
    patch_gotham_316382,
    patch_stock_file,
)

__all__ = [
    "BRUCE_PVT_SHA256",
    "GOTHAM_316382_SHA256",
    "PatchError",
    "extract_hcd_bytes",
    "extract_hcd_to_files",
    "generate_manifest",
    "patch_bruce_pvt",
    "patch_gotham_316382",
    "patch_stock_file",
    "render_c_header",
    "verify_manifest",
    "write_manifest",
]
