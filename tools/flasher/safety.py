# SPDX-License-Identifier: MIT
"""Hardware safety guards, image inspection, region protection, and JSONL audit log."""

from __future__ import annotations

import hashlib
import json
import struct
from dataclasses import asdict, dataclass
from datetime import datetime, timezone
from pathlib import Path
from typing import Any

from .usb_ids import (
    APP_A_ADDR,
    APP_A_SIZE,
    APP_B_ADDR,
    APP_B_SIZE,
    BL_A_ADDR,
    BL_A_SIZE,
    BL_B_ADDR,
    BL_B_SIZE,
    BUILDINFO_DEFAULT_OFFSET,
    BUILDINFO_FOOTER,
    BUILDINFO_MAGIC,
    BUILDINFO_SIZE,
    DTCM_BASE,
    DTCM_SIZE,
    EXPECTED_DIGPROG_FAMILY,
    EXPECTED_DIGPROG_VALUE,
    FLASH_BASE,
    FLASH_END,
    IVT_HEADER_BYTES,
    JEDEC_FLASH_IDS,
    PROTECTED_RANGES,
)


class SafetyError(RuntimeError):
    """Raised when a hardware safety invariant would be violated."""


@dataclass(frozen=True)
class SerialCheck:
    serial_prefix: str
    revision: str  # EARLY_DVT | DVT | PVT | UNKNOWN
    allowed: bool
    hard_blocked: bool
    requires_backup: bool
    message: str


@dataclass(frozen=True)
class HardwareCheck:
    allowed: bool
    serial_check: SerialCheck
    digprog_ok: bool
    jedec_ok: bool
    flash_name: str | None
    warnings: list[str]
    errors: list[str]


@dataclass(frozen=True)
class IvtHeader:
    offset: int
    header_be: int
    entry: int
    dcd: int
    boot_data: int
    self_addr: int
    csf: int


@dataclass(frozen=True)
class BuildInfo:
    offset: int
    magic: int
    footer: int
    build_number: int | None
    target_hint: str | None


@dataclass(frozen=True)
class ImageInfo:
    size: int
    sha256: str
    ivt: IvtHeader | None
    build_info: BuildInfo | None
    initial_sp: int | None
    reset_handler: int | None
    target_slot: str  # app_a | app_b | bl_a | bl_b | dtcm_ram | unknown
    max_slot_size: int | None
    size_ok: bool
    is_signed: bool
    errors: list[str]


def mask_serial(serial: str | None) -> str:
    """Keep revision prefix visible while masking identifying trailing characters."""
    if not serial:
        return ""
    s = serial.strip()
    if len(s) <= 4:
        return s[:2] + "*" * max(0, len(s) - 2)
    return s[:4] + "*" * (len(s) - 4)


def classify_serial(serial: str | None) -> SerialCheck:
    """Classify H2B revision strictly from serial prefix; conservative when empty."""
    cleaned = (serial or "").strip()
    if not cleaned:
        return SerialCheck(
            serial_prefix="",
            revision="UNKNOWN",
            allowed=False,
            hard_blocked=False,
            requires_backup=True,
            message="Serial unreadable (likely SDP/Flashloader mode); capture serial in 18D1:9400 OEM mode first.",
        )

    prefix2 = cleaned[:2]
    prefix4 = cleaned[:4]

    if prefix2 in {"91", "92", "93", "94"}:
        return SerialCheck(
            serial_prefix=prefix2,
            revision="EARLY_DVT",
            allowed=False,
            hard_blocked=True,
            requires_backup=True,
            message=f"Early DVT serial prefix {prefix2} is strictly blocked from flashing/fusing.",
        )

    if prefix2 in {"95", "96", "97"} or (
        len(prefix4) == 4 and prefix4.isdigit() and 9800 <= int(prefix4) <= 9809
    ):
        return SerialCheck(
            serial_prefix=prefix4 if prefix2 == "98" else prefix2,
            revision="DVT",
            allowed=True,
            hard_blocked=False,
            requires_backup=True,
            message=f"DVT unit ({prefix4 if prefix2 == '98' else prefix2}); full 16 MiB backup required before writing.",
        )

    return SerialCheck(
        serial_prefix=prefix2,
        revision="PVT",
        allowed=True,
        hard_blocked=False,
        requires_backup=False,
        message=f"PVT production unit ({prefix2}).",
    )


def validate_hardware(
    digprog: int | None,
    jedec_id: int | None,
    serial: str | None,
    *,
    allow_unknown_serial: bool = False,
) -> HardwareCheck:
    """Validate SoC DIGPROG, NOR JEDEC ID, and serial revision together."""
    serial_check = classify_serial(serial)
    warnings: list[str] = []
    errors: list[str] = []

    if serial_check.hard_blocked:
        errors.append(serial_check.message)
    elif serial_check.revision == "UNKNOWN":
        if allow_unknown_serial:
            warnings.append(serial_check.message)
        else:
            errors.append(serial_check.message)
    elif serial_check.revision == "DVT":
        warnings.append(serial_check.message)

    digprog_ok = False
    if digprog is None:
        errors.append("USB_ANALOG_DIGPROG (0x400D8260) could not be read.")
    elif digprog == EXPECTED_DIGPROG_VALUE:
        digprog_ok = True
    elif (digprog >> 16) == EXPECTED_DIGPROG_FAMILY:
        digprog_ok = True
        warnings.append(
            f"Unexpected RT106x silicon revision in DIGPROG=0x{digprog:08X} (expected 0x{EXPECTED_DIGPROG_VALUE:08X})."
        )
    else:
        errors.append(f"Unsupported SoC DIGPROG=0x{digprog:08X} (expected i.MX RT106x 0x006Cxxxx).")

    jedec_ok = False
    flash_name: str | None = None
    if jedec_id is None:
        errors.append("NOR flash JEDEC ID could not be read.")
    elif jedec_id in JEDEC_FLASH_IDS:
        vendor, part, alias = JEDEC_FLASH_IDS[jedec_id]
        flash_name = f"{vendor} {part} ({alias})"
        jedec_ok = True
    else:
        errors.append(f"Unsupported NOR flash JEDEC ID 0x{jedec_id:04X} (expected 0x17C8 or 0x17EF).")

    return HardwareCheck(
        allowed=len(errors) == 0,
        serial_check=serial_check,
        digprog_ok=digprog_ok,
        jedec_ok=jedec_ok,
        flash_name=flash_name,
        warnings=warnings,
        errors=errors,
    )


def _slot_for_address(addr: int | None) -> tuple[str, int | None]:
    if addr is None:
        return "unknown", None
    if APP_A_ADDR <= addr < APP_A_ADDR + APP_A_SIZE:
        return "app_a", APP_A_SIZE
    if APP_B_ADDR <= addr < APP_B_ADDR + APP_B_SIZE:
        return "app_b", APP_B_SIZE
    if BL_A_ADDR <= addr < BL_A_ADDR + BL_A_SIZE:
        return "bl_a", BL_A_SIZE
    if BL_B_ADDR <= addr < BL_B_ADDR + BL_B_SIZE:
        return "bl_b", BL_B_SIZE
    if DTCM_BASE <= addr < DTCM_BASE + DTCM_SIZE:
        return "dtcm_ram", DTCM_SIZE
    return "unknown", None


def _parse_ivt_at(data: bytes, offset: int) -> IvtHeader | None:
    if offset + 0x20 > len(data):
        return None
    if data[offset : offset + 4] != IVT_HEADER_BYTES:
        return None
    header_be = struct.unpack_from(">I", data, offset)[0]
    entry, _res1, dcd, boot_data, self_addr, csf, _res2 = struct.unpack_from("<7I", data, offset + 4)
    return IvtHeader(
        offset=offset,
        header_be=header_be,
        entry=entry,
        dcd=dcd,
        boot_data=boot_data,
        self_addr=self_addr,
        csf=csf,
    )


def _parse_build_info(data: bytes) -> BuildInfo | None:
    candidates: list[int] = []
    if len(data) >= BUILDINFO_DEFAULT_OFFSET + BUILDINFO_SIZE:
        candidates.append(BUILDINFO_DEFAULT_OFFSET)
    scan_limit = min(len(data) - BUILDINFO_SIZE + 1, 0x2000)
    for off in range(0, max(0, scan_limit), 4):
        if off != BUILDINFO_DEFAULT_OFFSET:
            candidates.append(off)

    for off in candidates:
        magic = struct.unpack_from("<I", data, off)[0]
        if magic != BUILDINFO_MAGIC:
            continue
        footer = struct.unpack_from("<I", data, off + BUILDINFO_SIZE - 4)[0]
        if footer != BUILDINFO_FOOTER:
            continue
        block = data[off : off + BUILDINFO_SIZE]
        # BuildInfo stores a u32 build number near +0x04/+0x08 when populated; guard conservatively.
        bnum = struct.unpack_from("<I", block, 4)[0]
        build_number = bnum if 0 < bnum < 10_000_000 else None
        raw_ascii = "".join(chr(b) if 32 <= b < 127 else " " for b in block[8:-4])
        hint = None
        for token in raw_ascii.split():
            if len(token) >= 4 and any(k in token.lower() for k in ("bruce", "gotham", "suf", "yeti")):
                hint = token[:48]
                break
        return BuildInfo(offset=off, magic=magic, footer=footer, build_number=build_number, target_hint=hint)
    return None


def inspect_firmware_image(data: bytes) -> ImageInfo:
    """Parse IVT, BuildInfo, vector table Reset_Handler, target slot, SHA-256, and size limits."""
    errors: list[str] = []
    digest = hashlib.sha256(data).hexdigest()
    size = len(data)

    if size == 0:
        return ImageInfo(
            size=0,
            sha256=digest,
            ivt=None,
            build_info=None,
            initial_sp=None,
            reset_handler=None,
            target_slot="unknown",
            max_slot_size=None,
            size_ok=False,
            is_signed=False,
            errors=["Firmware image is empty."],
        )

    ivt = _parse_ivt_at(data, 0) or _parse_ivt_at(data, 0x400) or _parse_ivt_at(data, 0x600) or _parse_ivt_at(data, 0x1000)
    build_info = _parse_build_info(data)

    initial_sp: int | None = None
    reset_handler: int | None = None
    if size >= 8:
        cand_sp, cand_reset = struct.unpack_from("<2I", data, 0)
        # Skip vector parse when offset 0 holds the IVT header itself.
        if not (ivt and ivt.offset == 0):
            initial_sp = cand_sp
            reset_handler = cand_reset

    slot_probe = reset_handler if _slot_for_address(reset_handler)[0] != "unknown" else None
    if slot_probe is None and ivt is not None:
        slot_probe = ivt.entry if _slot_for_address(ivt.entry)[0] != "unknown" else ivt.self_addr

    target_slot, max_slot_size = _slot_for_address(slot_probe)
    size_ok = True
    if max_slot_size is not None and size > max_slot_size:
        size_ok = False
        errors.append(
            f"Image size {size} bytes exceeds {target_slot} limit ({max_slot_size} bytes)."
        )
    if ivt is None and build_info is None and target_slot == "unknown":
        errors.append("No valid NXP IVT, Google BuildInfo, or recognized target slot Reset_Handler found.")

    is_suf_xip = bool(build_info and (build_info.target_hint or "").startswith("SUF-"))
    is_suf_ram = bool(ivt and ivt.offset == 0x400 and ivt.self_addr == DTCM_BASE + 0x400
                      and not any((ivt.boot_data, ivt.dcd, ivt.csf)))
    if is_suf_xip:
        # Real Google Bootloader A XIP layout (FIELD_RETURN / HAB OPEN):
        # vectors @ 0x000 (slot[7] -> IVT @ 0x600), BuildInfo @ 0x400,
        # IVT @ 0x600 (entry=APP_A_ADDR, boot_data=APP_A_ADDR+0x620, csf=APP_A_ADDR+0x630),
        # minimal empty HAB 4.2 CSF header @ 0x630, text @ 0x640.
        vector_ok = False
        if len(data) >= 0x640:
            initial_sp, reset_handler = struct.unpack_from("<2I", data, 0)
            ivt_ptr = struct.unpack_from("<I", data, 7 * 4)[0]
            csf_hdr = struct.unpack_from("<I", data, 0x630)[0]
            vector_ok = (
                initial_sp == DTCM_BASE + DTCM_SIZE
                and reset_handler % 2 == 1
                and APP_A_ADDR + 0x640 <= reset_handler - 1 < APP_A_ADDR + size
                and ivt_ptr == APP_A_ADDR + 0x600
                and csf_hdr == 0x420400D4
            )
        if not (
            vector_ok
            and ivt
            and ivt.offset == 0x600
            and ivt.self_addr == APP_A_ADDR + 0x600
            and ivt.entry == APP_A_ADDR
            and ivt.boot_data == APP_A_ADDR + 0x620
            and ivt.csf == APP_A_ADDR + 0x630
            and ivt.dcd == 0
        ):
            errors.append("Experimental SUF image has inconsistent IVT or vectors.")
    elif is_suf_ram:
        vector_ok = False
        if len(data) >= 174 * 4:
            initial_sp, reset_handler = struct.unpack_from("<2I", data, 0)
            vector_ok = (
                initial_sp == DTCM_BASE + DTCM_SIZE
                and reset_handler % 2 == 1
                and DTCM_BASE + 174 * 4 <= reset_handler - 1 < DTCM_BASE + size
            )
        if not (
            vector_ok
            and ivt
            and ivt.offset == 0x400
            and ivt.self_addr == DTCM_BASE + 0x400
            and ivt.entry == reset_handler
            and not any((ivt.boot_data, ivt.dcd, ivt.csf))
        ):
            errors.append("Experimental SUF image has inconsistent IVT or vectors.")

    return ImageInfo(
        size=size,
        sha256=digest,
        ivt=ivt,
        build_info=build_info,
        initial_sp=initial_sp,
        reset_handler=reset_handler,
        target_slot=target_slot,
        max_slot_size=max_slot_size,
        size_ok=size_ok,
        is_signed=bool(ivt is not None and ivt.csf != 0),
        errors=errors,
    )


def validate_write_range(addr: int, length: int, *, allow_protected: bool = False) -> None:
    """Block out-of-bounds NOR writes and writes overlapping FCB or BEE/Factory KVS."""
    if length <= 0:
        raise SafetyError(f"Write length must be positive, got {length}.")
    end = addr + length - 1
    if addr < FLASH_BASE or end > FLASH_END:
        raise SafetyError(
            f"Write range 0x{addr:08X}..0x{end:08X} is outside 16 MiB NOR flash (0x{FLASH_BASE:08X}..0x{FLASH_END:08X})."
        )
    if allow_protected:
        return
    for name, p_start, p_end in PROTECTED_RANGES:
        if addr <= p_end and end >= p_start:
            raise SafetyError(
                f"Write range 0x{addr:08X}..0x{end:08X} overlaps protected region {name} "
                f"(0x{p_start:08X}..0x{p_end:08X})."
            )


def check_inactive_slot_nonempty(first_8_bytes: bytes, slot_name: str = "inactive") -> None:
    """Abort dual-slot write if the fallback slot appears erased (0xFF * 8)."""
    if len(first_8_bytes) < 8:
        raise SafetyError(f"Need at least 8 bytes to inspect {slot_name} slot, got {len(first_8_bytes)}.")
    if first_8_bytes[:8] == b"\xff" * 8:
        raise SafetyError(
            f"Inactive slot ({slot_name}) is empty (0xFFFFFFFF:0xFFFFFFFF); refusing write to prevent single-slot brick."
        )


def _sanitize_details(details: dict[str, Any]) -> dict[str, Any]:
    out: dict[str, Any] = {}
    for key, value in details.items():
        if key == "serial" and isinstance(value, str):
            out[key] = mask_serial(value)
        elif isinstance(value, dict):
            out[key] = _sanitize_details(value)
        else:
            out[key] = value
    return out


class OperationLog:
    """Append-only JSONL audit logger with automatic serial masking."""

    def __init__(self, path: str | Path) -> None:
        self.path = Path(path)

    def record(self, action: str, status: str, **details: Any) -> dict[str, Any]:
        entry = {
            "timestamp": datetime.now(timezone.utc).isoformat(),
            "action": action,
            "status": status,
            "details": _sanitize_details(details),
        }
        self.path.parent.mkdir(parents=True, exist_ok=True)
        with self.path.open("a", encoding="utf-8") as fh:
            fh.write(json.dumps(entry, sort_keys=True) + "\n")
        return entry


def to_jsonable(obj: Any) -> Any:
    if hasattr(obj, "__dataclass_fields__"):
        return asdict(obj)
    return obj
