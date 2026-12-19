#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Static ARM Cortex-M7 ELF linkage and call-graph reachability auditor (MIT).

Inspects compiled ELFs in firmware/build/ using arm-none-eabi-{nm,readelf,objdump,size}
and compares binary sizes/SHA-256 digests against releases/v0.2.0-alpha/.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
import subprocess
import sys
from collections import deque
from pathlib import Path
from typing import Any

REPO_ROOT = Path(__file__).resolve().parents[2]
BUILD_DIR = REPO_ROOT / "firmware" / "build"
BASELINE_DIR = REPO_ROOT / "releases" / "v0.2.0-alpha"

ELFS: tuple[str, ...] = (
    "suf-ram",
    "suf-xip",
    "suf-ram-integ",
    "suf-xip-integ",
    "suf-ram-minimal",
    "suf-xip-minimal",
)

ROOT_SYMBOLS: tuple[str, ...] = (
    "Reset_Handler",
    "SysTick_Handler",
    "GPIO2_Combined_0_15_IRQHandler",
    "USB_OTG1_IRQHandler",
    "main",
)

TRACKED_MODULES: tuple[str, ...] = (
    "settings",
    "journal",
    "nor_store",
    "input_pipeline",
    "haptics",
    "profiles/profile_xinput",
    "profiles/profile_universal_hid",
    "profiles/profile_stadia",
    "profiles/profile_switch_pro",
    "profiles/profile_ds4",
    "profiles/profile_manager",
    "profiles/profile_suf_vendor",
    "wm8904",
    "ts3a227e",
    "audio_manager",
    "uac_bridge",
    "pcm_stream",
    "audio_runtime",
    "sai_edma",
    "bt_protocol",
    "hci_h4",
    "hci_boot",
    "hci_dispatch",
    "hci_acl",
    "hci_acl_tx",
    "l2cap_classic",
    "sdp_classic",
    "hid_classic",
    "ble_crypto",
    "ble_hogp",
    "bt_runtime",
    "power",
    "recovery",
    "wifi_manager",
    "usb_descriptors",
    "usb_device",
    "usb_audio",
    "tud_xinput",
    "audio_device",
    "runtime",
    "hal_rt1061",
)

REQUIRED_SYMBOLS: dict[str, tuple[str, ...]] = {
    "suf-xip": (
        "suf_runtime_tick",
        "suf_bt_runtime_tick",
        "suf_audio_runtime_init",
        "suf_hci_dispatch_event",
    ),
    "suf-xip-integ": (
        "suf_usb_audio_sof_cb",
        "audiod_open",
    ),
}

_FUNC_HDR_RE = re.compile(r"^([0-9a-fA-F]{8})\s+<([^>]+)>:")
_INSN_RE = re.compile(r"^\s*([0-9a-fA-F]+):\t([0-9a-fA-F ]+?)\s*\t([a-z][a-z0-9.]*)(?:\t(.*))?$")
_BRANCH_TARGET_RE = re.compile(r"\b([0-9a-fA-F]{6,8})\s+<([^>+]+)(?:\+0x[0-9a-fA-F]+)?>")
_WORD_RE = re.compile(r"^\s*([0-9a-fA-F]+):\t([0-9a-fA-F]{8})\s*\t\.word\t0x([0-9a-fA-F]+)")
_COMMENT_ADDR_RE = re.compile(r"(?:;\s*0x|@\s*\()([0-9a-fA-F]{6,8})\b")
_SIZE_RE = re.compile(r"^\s*(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+[0-9a-fA-F]+\s+")
_SEC_HDR_RE = re.compile(r"^\s*\[\s*\d+\]\s+(\S+)\s+(\S+)\s+([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+([0-9a-fA-F]+)")
_ELF_SYM_RE = re.compile(
    r"^\s*\d+:\s+([0-9a-fA-F]{8})\s+(\d+)\s+(FUNC|OBJECT|NOTYPE)\s+\S+\s+\S+\s+(\S+)\s+(\S+)$"
)
_MAP_SEC_LINE_RE = re.compile(r"^\s+0x([0-9a-fA-F]{8})\s+0x([0-9a-fA-F]+)\s+(\S+\.o)\s*$")
_MAP_CONT_RE = re.compile(r"^\s+(\.\S+)\s+0x([0-9a-fA-F]{8})\s+0x([0-9a-fA-F]+)\s+(\S+\.o)\s*$")
_MAP_SYM_RE = re.compile(r"^\s+0x([0-9a-fA-F]{8})\s+([A-Za-z_][A-Za-z0-9_.]*)\s*$")

_BRANCH_OPS = frozenset({
    "b", "b.n", "b.w", "bl", "blx",
    "beq", "bne", "bcs", "bhs", "bcc", "blo", "bmi", "bpl", "bvs", "bvc",
    "bhi", "bls", "bge", "blt", "bgt", "ble",
    "beq.n", "bne.n", "bcs.n", "bhs.n", "bcc.n", "blo.n", "bmi.n", "bpl.n",
    "bvs.n", "bvc.n", "bhi.n", "bls.n", "bge.n", "blt.n", "bgt.n", "ble.n",
    "beq.w", "bne.w", "bcs.w", "bhs.w", "bcc.w", "blo.w", "bmi.w", "bpl.w",
    "bvs.w", "bvc.w", "bhi.w", "bls.w", "bge.w", "blt.w", "bgt.w", "ble.w",
})


def _run(cmd: list[str]) -> str:
    proc = subprocess.run(cmd, capture_output=True, text=True, check=True)
    return proc.stdout


def _sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def _normalize_module(obj_path: str) -> str | None:
    norm = obj_path.replace("\\", "/")
    if "/tusb/" in norm:
        stem = Path(norm).stem
        if stem == "audio_device":
            return "audio_device"
        return f"tusb/{stem}"
    m = re.search(r"/(?:xip|ram)(?:-(?:integ|minimal))?/(.+)\.o$", norm)
    if not m:
        return None
    rel = m.group(1)
    if rel.startswith("profiles/"):
        return rel
    return Path(rel).name


def _parse_map_ranges(map_path: Path) -> list[tuple[int, int, str]]:
    """Return sorted (start, end, module) address ranges from GNU ld .map output."""
    if not map_path.is_file():
        return []
    ranges: list[tuple[int, int, str]] = []
    in_memory_map = False
    for line in map_path.read_text(encoding="utf-8", errors="replace").splitlines():
        if line.startswith("Linker script and memory map"):
            in_memory_map = True
            continue
        if not in_memory_map:
            continue
        if line.startswith("OUTPUT("):
            break
        m = _MAP_CONT_RE.match(line) or _MAP_SEC_LINE_RE.match(line)
        if m:
            if m.re is _MAP_CONT_RE:
                addr_hex, size_hex, obj = m.group(2), m.group(3), m.group(4)
            else:
                addr_hex, size_hex, obj = m.group(1), m.group(2), m.group(3)
            addr, size = int(addr_hex, 16), int(size_hex, 16)
            mod = _normalize_module(obj)
            if addr != 0 and size != 0 and mod:
                ranges.append((addr, addr + size, mod))
    ranges.sort()
    return ranges


def _addr_to_module(addr: int, ranges: list[tuple[int, int, str]]) -> str | None:
    for start, end, mod in ranges:
        if start <= addr < end:
            return mod
    return None


def _parse_sections(elf_path: Path) -> list[tuple[str, int, int, int]]:
    """Return list of (name, vaddr, file_off, size) for allocated PROGBITS sections."""
    out = _run(["arm-none-eabi-readelf", "-S", "-W", str(elf_path)])
    sections: list[tuple[str, int, int, int]] = []
    for line in out.splitlines():
        m = _SEC_HDR_RE.match(line)
        if not m:
            continue
        name, stype, addr_h, off_h, size_h = m.groups()
        size = int(size_h, 16)
        if stype == "PROGBITS" and size > 0 and name in {".text", ".rodata", ".data", ".isr_vector"}:
            sections.append((name, int(addr_h, 16), int(off_h, 16), size))
    return sections


def _parse_symbols(elf_path: Path) -> tuple[dict[str, int], dict[int, str]]:
    """Return (sym_to_addr, func_addr_to_name) using readelf -s -W (excludes OBJECT tables)."""
    out = _run(["arm-none-eabi-readelf", "-s", "-W", str(elf_path)])
    sym_to_addr: dict[str, int] = {}
    func_addrs: dict[int, str] = {}
    for line in out.splitlines():
        m = _ELF_SYM_RE.match(line)
        if not m:
            continue
        addr_h, _size_s, stype, ndx, name = m.groups()
        if ndx in {"UND", "ABS"} or name.startswith("$"):
            continue
        addr = int(addr_h, 16) & ~1
        sym_to_addr[name] = addr
        if stype == "FUNC" and addr != 0:
            func_addrs.setdefault(addr, name)
    return sym_to_addr, func_addrs


def _parse_size(elf_path: Path) -> dict[str, int]:
    out = _run(["arm-none-eabi-size", str(elf_path)])
    for line in out.splitlines()[1:]:
        m = _SIZE_RE.match(line)
        if m:
            return {
                "text": int(m.group(1)),
                "data": int(m.group(2)),
                "bss": int(m.group(3)),
                "dec": int(m.group(4)),
            }
    return {"text": 0, "data": 0, "bss": 0, "dec": 0}


def _build_word_reader(elf_bytes: bytes, sections: list[tuple[str, int, int, int]]):
    def read_u32(addr: int) -> int | None:
        for _name, vaddr, foff, size in sections:
            if vaddr <= addr and addr + 4 <= vaddr + size:
                rel = addr - vaddr
                return struct.unpack_from("<I", elf_bytes, foff + rel)[0]
        return None
    return read_u32


def _analyze_call_graph(
    elf_path: Path,
    sym_to_addr: dict[str, int],
    func_addrs: dict[int, str],
) -> tuple[set[str], dict[str, set[str]]]:
    """Compute statically reachable functions from ROOT_SYMBOLS via bl/b and fn-ptr refs."""
    elf_bytes = elf_path.read_bytes()
    sections = _parse_sections(elf_path)
    read_u32 = _build_word_reader(elf_bytes, sections)

    # Disassemble .text to gather per-function direct edges and literal-pool / table refs.
    dis = _run(["arm-none-eabi-objdump", "-d", str(elf_path)])
    edges: dict[str, set[str]] = {}
    data_refs: dict[str, set[int]] = {}
    current_fn: str | None = None

    for line in dis.splitlines():
        hm = _FUNC_HDR_RE.match(line)
        if hm:
            current_fn = hm.group(2)
            edges.setdefault(current_fn, set())
            data_refs.setdefault(current_fn, set())
            continue
        if current_fn is None:
            continue
        wm = _WORD_RE.match(line)
        if wm:
            val = int(wm.group(3), 16)
            if (val & 1) == 1 and (val & ~1) in func_addrs:
                edges[current_fn].add(func_addrs[val & ~1])
            elif val != 0:
                data_refs[current_fn].add(val)
            continue
        im = _INSN_RE.match(line)
        if not im:
            continue
        op, operands = im.group(3), im.group(4) or ""
        if op in _BRANCH_OPS:
            bm = _BRANCH_TARGET_RE.search(operands)
            if bm:
                tgt = bm.group(2)
                if tgt != current_fn:
                    edges[current_fn].add(tgt)
        for cm in _COMMENT_ADDR_RE.finditer(operands):
            ref_addr = int(cm.group(1), 16)
            val = read_u32(ref_addr)
            if val is not None and (val & 1) == 1 and (val & ~1) in func_addrs:
                edges[current_fn].add(func_addrs[val & ~1])
            elif ref_addr != 0:
                data_refs[current_fn].add(ref_addr)

    # Also harvest function pointers inside .data and .rodata tables referenced from code.
    global_fn_ptrs: set[str] = set()
    for name, vaddr, foff, size in sections:
        if name != ".data":
            continue
        for off in range(0, size - 3, 4):
            val = struct.unpack_from("<I", elf_bytes, foff + off)[0]
            if (val & 1) == 1 and (val & ~1) in func_addrs:
                global_fn_ptrs.add(func_addrs[val & ~1])

    # Scan bounded windows of referenced constant tables in .text/.rodata/.data.
    for fn, refs in list(data_refs.items()):
        for ref in refs:
            if ref in func_addrs:
                edges[fn].add(func_addrs[ref])
            for step in range(0, 128, 4):
                word = read_u32(ref + step)
                if word is None:
                    break
                if (word & 1) == 1 and (word & ~1) in func_addrs:
                    edges[fn].add(func_addrs[word & ~1])

    roots = [r for r in ROOT_SYMBOLS if r in sym_to_addr or r in edges]
    reachable: set[str] = set()
    queue: deque[str] = deque(roots)
    while queue:
        fn = queue.popleft()
        if fn in reachable:
            continue
        reachable.add(fn)
        for nxt in edges.get(fn, ()):
            if nxt not in reachable:
                queue.append(nxt)
    # Include function pointers stored in initialized .data (e.g. runtime ops tables).
    for fn in global_fn_ptrs:
        if fn not in reachable:
            queue.append(fn)
    while queue:
        fn = queue.popleft()
        if fn in reachable:
            continue
        reachable.add(fn)
        for nxt in edges.get(fn, ()):
            if nxt not in reachable:
                queue.append(nxt)

    return reachable, edges


def audit_elf(name: str, build_dir: Path = BUILD_DIR, baseline_dir: Path = BASELINE_DIR) -> dict[str, Any]:
    elf_path = build_dir / f"{name}.elf"
    bin_path = build_dir / f"{name}.bin"
    map_path = build_dir / f"{name}.elf.map"
    if not elf_path.is_file():
        return {"name": name, "present": False, "error": f"Missing {elf_path}"}

    sym_to_addr, func_addrs = _parse_symbols(elf_path)
    map_ranges = _parse_map_ranges(map_path)
    sizes = _parse_size(elf_path)
    reachable, _edges = _analyze_call_graph(elf_path, sym_to_addr, func_addrs)

    # Classify tracked modules: linked & reachable vs linked-unreachable vs unlinked.
    mod_linked_syms: dict[str, list[str]] = {m: [] for m in TRACKED_MODULES}
    mod_reach_syms: dict[str, list[str]] = {m: [] for m in TRACKED_MODULES}
    for addr, sym in func_addrs.items():
        mod = _addr_to_module(addr, map_ranges)
        if mod in mod_linked_syms:
            mod_linked_syms[mod].append(sym)
            if sym in reachable:
                mod_reach_syms[mod].append(sym)

    modules: dict[str, dict[str, Any]] = {}
    for mod in TRACKED_MODULES:
        linked = sorted(mod_linked_syms[mod])
        reach = sorted(mod_reach_syms[mod])
        if reach:
            status = "reachable"
        elif linked:
            status = "linked_not_reached"
        else:
            status = "not_linked"
        modules[mod] = {
            "status": status,
            "linked_count": len(linked),
            "reachable_count": len(reach),
        }

    bin_info: dict[str, Any] = {"present": bin_path.is_file()}
    if bin_path.is_file():
        bin_info["size_bytes"] = bin_path.stat().st_size
        bin_info["sha256"] = _sha256_file(bin_path)

    baseline_name = "suf-ram.bin" if name.startswith("suf-ram") else "suf-xip.bin"
    baseline_path = baseline_dir / baseline_name
    if bin_path.is_file() and baseline_path.is_file():
        b_size = baseline_path.stat().st_size
        b_sha = _sha256_file(baseline_path)
        bin_info["baseline_file"] = str(baseline_path.relative_to(REPO_ROOT)) if baseline_path.is_relative_to(REPO_ROOT) else str(baseline_path)
        bin_info["baseline_size_bytes"] = b_size
        bin_info["baseline_sha256"] = b_sha
        bin_info["delta_bytes"] = bin_info["size_bytes"] - b_size

    required = REQUIRED_SYMBOLS.get(name, ())
    missing_req = [s for s in required if s not in sym_to_addr]
    unreachable_req = [s for s in required if s in sym_to_addr and s not in reachable]

    return {
        "name": name,
        "present": True,
        "sizes": sizes,
        "binary": bin_info,
        "total_functions": len(func_addrs),
        "reachable_functions": len([f for f in func_addrs.values() if f in reachable]),
        "roots_present": [r for r in ROOT_SYMBOLS if r in sym_to_addr],
        "required_symbols": list(required),
        "missing_required_symbols": missing_req,
        "unreachable_required_symbols": unreachable_req,
        "modules": modules,
    }


def run_audit(build_dir: Path = BUILD_DIR, baseline_dir: Path = BASELINE_DIR) -> dict[str, Any]:
    reports = [audit_elf(name, build_dir=build_dir, baseline_dir=baseline_dir) for name in ELFS]
    failures: list[str] = []
    for rep in reports:
        if rep["name"] in REQUIRED_SYMBOLS:
            if not rep.get("present"):
                failures.append(f"{rep['name']}: ELF missing")
            for sym in rep.get("missing_required_symbols", []):
                failures.append(f"{rep['name']}: missing required symbol {sym}")
    return {
        "build_dir": str(build_dir),
        "baseline_dir": str(baseline_dir),
        "check_ok": not failures,
        "check_failures": failures,
        "elfs": reports,
    }


def render_markdown(report: dict[str, Any]) -> str:
    lines = [
        "# ARM Linkage & Reachability Audit",
        "",
        f"- Check status: **{'PASS' if report['check_ok'] else 'FAIL'}**",
    ]
    if report["check_failures"]:
        for fail in report["check_failures"]:
            lines.append(f"  - FAIL: `{fail}`")
    lines.extend([
        "",
        "| ELF | text | data | bss | bin bytes | delta vs v0.2.0 | reachable/total fn |",
        "|---|---:|---:|---:|---:|---:|---:|",
    ])
    for rep in report["elfs"]:
        if not rep.get("present"):
            lines.append(f"| `{rep['name']}` | MISSING | - | - | - | - | - |")
            continue
        sz = rep["sizes"]
        bi = rep["binary"]
        delta = bi.get("delta_bytes")
        delta_s = f"{delta:+d}" if delta is not None else "n/a"
        lines.append(
            f"| `{rep['name']}` | {sz['text']} | {sz['data']} | {sz['bss']} | "
            f"{bi.get('size_bytes', '-')} | {delta_s} | "
            f"{rep['reachable_functions']}/{rep['total_functions']} |"
        )
    xip = next((r for r in report["elfs"] if r["name"] == "suf-xip" and r.get("present")), None)
    if xip:
        lines.extend(["", "## `suf-xip` Module Reachability", "", "| Module | Status | Linked | Reachable |", "|---|---|---:|---:|"])
        for mod, info in xip["modules"].items():
            lines.append(f"| `{mod}` | {info['status']} | {info['linked_count']} | {info['reachable_count']} |")
    return "\n".join(lines) + "\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Static ARM ELF linkage & call-graph auditor.")
    parser.add_argument("--json", dest="json_path", type=Path, help="Write JSON report to path.")
    parser.add_argument("--markdown", dest="md_path", type=Path, help="Write Markdown report to path.")
    parser.add_argument("--check", action="store_true", help="Exit non-zero if required symbols are missing.")
    parser.add_argument("--build-dir", type=Path, default=BUILD_DIR)
    parser.add_argument("--baseline-dir", type=Path, default=BASELINE_DIR)
    args = parser.parse_args(argv)

    report = run_audit(build_dir=args.build_dir, baseline_dir=args.baseline_dir)
    if args.json_path:
        args.json_path.parent.mkdir(parents=True, exist_ok=True)
        args.json_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    if args.md_path:
        args.md_path.parent.mkdir(parents=True, exist_ok=True)
        args.md_path.write_text(render_markdown(report), encoding="utf-8")

    print(render_markdown(report), end="")
    if args.check and not report["check_ok"]:
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
