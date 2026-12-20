# SPDX-License-Identifier: MIT
"""Generate a private HCD provider from an exact, pinned local .hcd file."""
import argparse
from pathlib import Path
from extract_hcd import extract_hcd_bytes, render_c_header


def provider(data: bytes, expected_hash: str) -> str:
    parsed = extract_hcd_bytes(data)
    if parsed.data != data or parsed.sha256 != expected_hash.lower():
        raise ValueError("Expected one exact extracted HCD with the pinned SHA-256")
    return render_c_header(data) + """
#include <stdbool.h>
bool hal_bt_get_hcd_weak(void *ctx, const uint8_t **out, size_t *len) {
    (void)ctx;
    if (!out || !len) return false;
    *out = bcm43458f_hcd;
    *len = bcm43458f_hcd_len;
    return true;
}
"""


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("hcd", type=Path)
    parser.add_argument("sha256")
    args = parser.parse_args()
    print(provider(args.hcd.read_bytes(), args.sha256).replace("#pragma once", ""))
