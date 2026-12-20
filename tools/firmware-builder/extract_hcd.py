# SPDX-License-Identifier: MIT
"""Extract Broadcom BCM43458F .hcd patchram locally from a user-supplied stock binary."""

from __future__ import annotations

import hashlib
import struct
from dataclasses import dataclass
from pathlib import Path

HCI_DOWNLOAD_MINIDRIVER = 0xFC2E
HCI_WRITE_RAM = 0xFC4C
HCI_LAUNCH_RAM = 0xFC4E
HCD_MAGIC = bytes.fromhex("4c fc 46 00 00 22 00") + b"BRCMcfgS"


@dataclass(frozen=True)
class HcdExtractResult:
    offset: int
    size: int
    command_count: int
    write_ram_count: int
    sha256: str
    data: bytes


def _parse_hcd_at(blob: bytes, start: int) -> HcdExtractResult | None:
    pos = start
    end = len(blob)
    if not blob.startswith(HCD_MAGIC, start):
        return None
    cmd_count = 0
    write_count = 0

    while pos + 3 <= end:
        op, length = struct.unpack_from("<HB", blob, pos)
        pkt_end = pos + 3 + length
        if pkt_end > end:
            return None
        if op == HCI_WRITE_RAM:
            if length < 5:
                return None
            write_count += 1
            cmd_count += 1
            pos = pkt_end
        elif op == HCI_LAUNCH_RAM:
            if write_count == 0 or length != 4:
                return None
            cmd_count += 1
            pos = pkt_end
            raw = blob[start:pos]
            return HcdExtractResult(
                offset=start,
                size=len(raw),
                command_count=cmd_count,
                write_ram_count=write_count,
                sha256=hashlib.sha256(raw).hexdigest(),
                data=raw,
            )
        else:
            return None
    return None


def extract_hcd_bytes(blob: bytes) -> HcdExtractResult:
    """Check stock framing, not provenance. Download_Minidriver is sent separately."""
    idx = blob.find(HCD_MAGIC)
    if idx < 0:
        raise ValueError("Missing BCM43458F BRCMcfgS signature.")
    if blob.find(HCD_MAGIC, idx + 1) >= 0:
        raise ValueError("Ambiguous HCD. Supply one stock application image.")
    parsed = _parse_hcd_at(blob, idx)
    if parsed is None:
        raise ValueError("Malformed or truncated BCM43458F HCD.")
    return parsed


def render_c_header(data: bytes, symbol: str = "bcm43458f_hcd") -> str:
    """Format extracted .hcd bytes as a standalone C header."""
    lines = [
        "/* Locally extracted from user-supplied stock firmware — DO NOT COMMIT. */",
        "#pragma once",
        "#include <stddef.h>",
        "#include <stdint.h>",
        "",
        f"static const uint8_t {symbol}[] = {{",
    ]
    for i in range(0, len(data), 12):
        chunk = ", ".join(f"0x{b:02X}" for b in data[i : i + 12])
        lines.append(f"    {chunk},")
    lines.extend(
        [
            "};",
            f"static const size_t {symbol}_len = sizeof({symbol});",
            "",
        ]
    )
    return "\n".join(lines)


def extract_hcd_to_files(
    input_path: str | Path,
    out_hcd: str | Path | None = None,
    out_header: str | Path | None = None,
) -> HcdExtractResult:
    blob = Path(input_path).read_bytes()
    result = extract_hcd_bytes(blob)
    if out_hcd is not None:
        hcd_path = Path(out_hcd)
        hcd_path.parent.mkdir(parents=True, exist_ok=True)
        hcd_path.write_bytes(result.data)
    if out_header is not None:
        hdr_path = Path(out_header)
        hdr_path.parent.mkdir(parents=True, exist_ok=True)
        hdr_path.write_text(render_c_header(result.data), encoding="utf-8")
    return result
