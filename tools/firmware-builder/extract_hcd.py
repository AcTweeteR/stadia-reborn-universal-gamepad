"""Extract Broadcom BCM43458F .hcd patchram locally from a user-supplied stock binary."""

from __future__ import annotations

import hashlib
import struct
from dataclasses import dataclass
from pathlib import Path

HCI_DOWNLOAD_MINIDRIVER = 0xFC2E
HCI_WRITE_RAM = 0xFC4C
HCI_LAUNCH_RAM = 0xFC4E
DOWNLOAD_MINIDRIVER_SEQ = b"\x2e\xfc\x00"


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
    if pos + 3 > end:
        return None
    opcode, plen = struct.unpack_from("<HB", blob, pos)
    if opcode != HCI_DOWNLOAD_MINIDRIVER or plen != 0:
        return None
    pos += 3
    cmd_count = 1
    write_count = 0

    while pos + 3 <= end:
        op, length = struct.unpack_from("<HB", blob, pos)
        pkt_end = pos + 3 + length
        if pkt_end > end:
            return None
        if op == HCI_WRITE_RAM:
            if length < 4:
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
    """Scan binary for 0xFC2E -> N*0xFC4C -> 0xFC4E BCM43458F patchram sequence."""
    search_from = 0
    while True:
        idx = blob.find(DOWNLOAD_MINIDRIVER_SEQ, search_from)
        if idx < 0:
            break
        parsed = _parse_hcd_at(blob, idx)
        if parsed is not None:
            return parsed
        search_from = idx + 1
    raise ValueError("No valid BCM43458F .hcd sequence (0xFC2E -> 0xFC4C* -> 0xFC4E) found.")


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
