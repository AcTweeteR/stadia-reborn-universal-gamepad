# SPDX-License-Identifier: MIT
"""suf-cli: Unified cross-platform CLI for SUF flashing, diagnostics, and local builds (MIT)."""

from __future__ import annotations

import argparse
import importlib
import json
import sys
import time
from pathlib import Path
from typing import Any, Sequence

TOOLS_DIR = Path(__file__).resolve().parents[1]
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))
FW_BUILDER_DIR = TOOLS_DIR / "firmware-builder"
if str(FW_BUILDER_DIR) not in sys.path:
    sys.path.insert(0, str(FW_BUILDER_DIR))

from diagnostics.rate_probe import compute_rate_stats, probe_hid_device  # noqa: E402
from diagnostics.selfcheck import run_selfcheck  # noqa: E402
from flasher.backup import BackupCancelledError, compare_backups, run_backup  # noqa: E402
from flasher.flashloader import FlashloaderClient  # noqa: E402
from flasher.safety import (  # noqa: E402
    OperationLog,
    SafetyError,
    check_inactive_slot_nonempty,
    classify_serial,
    inspect_firmware_image,
    to_jsonable,
    validate_hardware,
    validate_write_range,
)
from flasher.sdp import SdpClient  # noqa: E402
from flasher.transport import DeviceDetector, HidTransport, MockTransport  # noqa: E402
from flasher.unlock import run_unlock  # noqa: E402
from flasher.usb_ids import (  # noqa: E402
    APP_A_ADDR,
    APP_A_SIZE,
    APP_B_ADDR,
    APP_B_SIZE,
    DTCM_BASE,
    EXPECTED_DIGPROG_VALUE,
    FLASH_SIZE,
    PID_NXP_FLASHLOADER,
    PID_NXP_SDP,
    VID_NXP_FLASHLOADER,
    VID_NXP_SDP,
)

extract_hcd = importlib.import_module("extract_hcd")
manifest_mod = importlib.import_module("manifest")
stock_patcher = importlib.import_module("stock_patcher")

EXIT_OK = 0
EXIT_ERROR = 1
EXIT_SAFETY = 2
EXIT_CANCELLED = 130


def _emit(payload: Any, as_json: bool = False) -> None:
    if as_json:
        print(json.dumps(payload, indent=2, default=to_jsonable))
    elif isinstance(payload, str):
        print(payload)
    else:
        print(json.dumps(payload, indent=2, default=to_jsonable))


def _parse_int_auto(val: str) -> int:
    return int(val, 0)


def _open_sdp(mock: bool, profile: str = "sdp_unlocked") -> tuple[SdpClient, Any]:
    if mock:
        tx = MockTransport(profile=profile)
        tx.open()
        return SdpClient(tx), tx
    tx = HidTransport(VID_NXP_SDP, PID_NXP_SDP)
    tx.open()
    return SdpClient(tx), tx


def _open_flashloader(
    mock: bool,
    *,
    serial: str = "990101234567",
    digprog: int = EXPECTED_DIGPROG_VALUE,
    jedec_id: int = 0x17EF,
    inactive_empty: bool = False,
) -> tuple[FlashloaderClient, Any]:
    if mock:
        tx = MockTransport(
            profile="flashloader",
            serial=serial,
            digprog=digprog,
            jedec_id=jedec_id,
            inactive_empty=inactive_empty,
        )
        tx.open()
        return FlashloaderClient(tx), tx
    tx = HidTransport(VID_NXP_FLASHLOADER, PID_NXP_FLASHLOADER)
    tx.open()
    return FlashloaderClient(tx), tx


def _cmd_detect(args: argparse.Namespace) -> int:
    if args.mock:
        devices = [MockTransport(profile="oem").detected_device()]
    else:
        devices = DeviceDetector().enumerate()
    if args.json:
        _emit({"simulation": args.mock, "devices": [to_jsonable(d) for d in devices]}, as_json=True)
    elif not devices:
        print("No supported Stadia/NXP/gamepad devices found.")
    else:
        for d in devices:
            extra = f" fw={d.fw_build}" if d.fw_build else ""
            if d.battery_pct is not None:
                extra += f" bat={d.battery_pct}%"
            print(f"{d.vid_pid} [{d.mode}] {d.product}{extra}")
    return EXIT_OK


def _cmd_diagnose(args: argparse.Namespace) -> int:
    if args.mock:
        dev = MockTransport(profile=args.mock_profile).detected_device()
        hab = "OPEN" if args.mock_profile == "sdp_unlocked" else ("CLOSED" if args.mock_profile == "sdp_locked" else None)
        serial_check = classify_serial(dev.serial) if dev.serial else classify_serial("")
        sc = run_selfcheck(dev.mode if dev.mode in {"oem", "sdp", "flashloader"} else "oem", mock=True)
        payload = {
            "simulation": True,
            "device": to_jsonable(dev),
            "hab_status": hab,
            "serial_check": to_jsonable(serial_check),
            "selfcheck": to_jsonable(sc),
        }
        _emit(payload, as_json=args.json)
        return EXIT_OK

    devices = DeviceDetector().enumerate()
    report: dict[str, Any] = {"devices": [to_jsonable(d) for d in devices]}
    for d in devices:
        if d.mode == "sdp":
            sdp, tx = _open_sdp(False)
            try:
                report["hab_status"] = sdp.hab_status()
            finally:
                tx.close()
        elif d.mode == "oem":
            report["serial_check"] = to_jsonable(classify_serial(d.serial))
    _emit(report, as_json=True)
    return EXIT_OK


def _read_image(path: Path) -> bytes:
    with path.open("rb") as stream:
        data = stream.read(FLASH_SIZE + 1)
    if len(data) > FLASH_SIZE:
        raise SafetyError("Image exceeds the maximum supported NOR capacity.")
    return data


def _cmd_inspect(args: argparse.Namespace) -> int:
    path = Path(args.image)
    info = inspect_firmware_image(_read_image(path))
    report = to_jsonable(info)
    report["installation_allowed"] = False
    errors = list(info.errors)
    if args.manifest is not None:
        errors.extend(manifest_mod.check_inspected_artifact(
            Path(args.manifest), path.name, info.target_slot, info.size, info.sha256
        ))
    report["errors"] = errors
    _emit(report, as_json=args.json)
    return EXIT_OK if info.size_ok and not errors else EXIT_SAFETY


def _cmd_backup(args: argparse.Namespace) -> int:
    regions = {
        "app_a": (APP_A_ADDR - 0x60000000, APP_A_SIZE),
        "app_b": (APP_B_ADDR - 0x60000000, APP_B_SIZE),
        "full": (0, FLASH_SIZE),
    }
    if args.region == "custom":
        if args.offset is None or args.length is None:
            print("--offset and --length are required for --region custom", file=sys.stderr)
            return EXIT_ERROR
        offset, length = args.offset, args.length
    else:
        offset, length = regions[args.region]
        if args.length is not None:
            length = args.length

    client, tx = _open_flashloader(args.mock, serial=args.serial or "990101234567")
    try:
        bin_path, man_path = run_backup(
            client,
            offset,
            length,
            args.out_dir,
            region_name=args.region,
            serial=args.serial,
        )
    except BackupCancelledError as exc:
        print(str(exc), file=sys.stderr)
        return EXIT_CANCELLED
    finally:
        tx.close()
    _emit({"simulation": args.mock, "bin": str(bin_path), "manifest": str(man_path)})
    return EXIT_OK


def _cmd_unlock(args: argparse.Namespace) -> int:
    profile = "sdp_unlocked" if args.mock_unlocked else "sdp_locked"
    sdp, tx = _open_sdp(args.mock, profile=profile)
    try:
        res = run_unlock(
            sdp,
            permanent=args.permanent,
            confirm_token=args.confirm,
            overrun_script=args.overrun_path,
            dry_run=args.dry_run,
        )
    except SafetyError as exc:
        print(str(exc), file=sys.stderr)
        return EXIT_SAFETY
    except FileNotFoundError as exc:
        print(str(exc), file=sys.stderr)
        return EXIT_ERROR
    finally:
        tx.close()
    _emit({"simulation": args.mock, **to_jsonable(res)})
    return EXIT_OK if (res.returncode in (0, None)) else EXIT_ERROR


def _cmd_flash(args: argparse.Namespace) -> int:
    data = _read_image(Path(args.image))
    info = inspect_firmware_image(data)
    if not info.size_ok or info.errors or args.allow_protected:
        print("; ".join(info.errors) or "Image size exceeds slot limit.", file=sys.stderr)
        return EXIT_SAFETY

    target_slot = info.target_slot if args.slot == "auto" else args.slot
    if target_slot not in {"app_a", "app_b", "dtcm_ram"}:
        print(f"Cannot determine valid target slot (got '{target_slot}').", file=sys.stderr)
        return EXIT_SAFETY
    if args.slot != "auto" and info.target_slot != args.slot:
        print(
            f"Slot mismatch: image targets '{info.target_slot}' but --slot '{args.slot}' was requested.",
            file=sys.stderr,
        )
        return EXIT_SAFETY

    client, tx = _open_flashloader(
        args.mock,
        serial=args.serial or "990101234567",
        digprog=args.digprog if args.digprog is not None else EXPECTED_DIGPROG_VALUE,
        jedec_id=args.jedec if args.jedec is not None else 0x17EF,
        inactive_empty=args.mock_inactive_empty,
    )
    oplog = OperationLog(args.log) if args.log else None
    try:
        digprog = args.digprog if args.digprog is not None else client.read_digprog()
        jedec_id = args.jedec if args.jedec is not None else (tx.jedec_id if isinstance(tx, MockTransport) else None)
        hw = validate_hardware(digprog, jedec_id, args.serial)
        if not hw.allowed:
            if oplog:
                oplog.record("flash", "blocked", serial=args.serial or "", errors=hw.errors)
            print("; ".join(hw.errors), file=sys.stderr)
            return EXIT_SAFETY

        if target_slot in {"app_a", "app_b"}:
            addr = APP_A_ADDR if target_slot == "app_a" else APP_B_ADDR
            inactive_addr = APP_B_ADDR if target_slot == "app_a" else APP_A_ADDR
            inactive_name = "app_b" if target_slot == "app_a" else "app_a"
            validate_write_range(addr, len(data), allow_protected=args.allow_protected)
            first_8 = client.read_memory(inactive_addr, 8)
            check_inactive_slot_nonempty(first_8, inactive_name)
            erase_len = (len(data) + 4095) & ~4095
            if not args.dry_run:
                client.flash_erase_region(addr, erase_len, allow_protected=args.allow_protected)
                client.write_memory(addr, data, allow_protected=args.allow_protected)
        else:
            addr = DTCM_BASE
            if not args.dry_run:
                client.write_memory(addr, data, guard_nor=False)

        if not args.dry_run:
            client.verify_memory(addr, data)
        status = "dry_run" if args.dry_run else "ok"
        if oplog:
            oplog.record(
                "flash",
                status,
                slot=target_slot,
                addr=f"0x{addr:08X}",
                size=len(data),
                sha256=info.sha256,
                serial=args.serial or "",
            )
        _emit(
            {
                "simulation": args.mock,
                "status": status,
                "slot": target_slot,
                "addr": f"0x{addr:08X}",
                "size": len(data),
                "sha256": info.sha256,
                "warnings": hw.warnings,
            }
        )
        return EXIT_OK
    except SafetyError as exc:
        if oplog:
            oplog.record("flash", "safety_error", error=str(exc), serial=args.serial or "")
        print(str(exc), file=sys.stderr)
        return EXIT_SAFETY
    finally:
        tx.close()


def _cmd_recover_slot_b(args: argparse.Namespace) -> int:
    if args.dry_run:
        _emit({"simulation": args.mock, "status": "dry_run", "action": "write SRC_GPR7 (0x400F8038) = 2 and Reset"})
        return EXIT_OK
    client, tx = _open_flashloader(args.mock)
    try:
        client.switch_to_slot_b()
    finally:
        tx.close()
    _emit({"simulation": args.mock, "status": "ok", "action": "switched_to_slot_b"})
    return EXIT_OK


def _cmd_compare_backups(args: argparse.Namespace) -> int:
    result = compare_backups(args.first, args.second)
    _emit(result)
    return EXIT_OK if result["matching"] else EXIT_SAFETY


def _cmd_verify_manifest(args: argparse.Namespace) -> int:
    res = manifest_mod.verify_manifest(args.manifest_path, target_path=args.target)
    _emit(res)
    return EXIT_OK if res["valid"] else EXIT_SAFETY


def _cmd_rate_probe(args: argparse.Namespace) -> int:
    if args.mock:
        period_ns = int(1_000_000_000 / args.expected_hz)
        start = time.monotonic_ns()
        ts = [start + i * period_ns for i in range(100)]
        stats = compute_rate_stats(ts, expected_hz=args.expected_hz)
    else:
        stats = probe_hid_device(args.vid, args.pid, duration_s=args.duration, expected_hz=args.expected_hz)
    _emit({"simulation": args.mock, **to_jsonable(stats)}, as_json=args.json)
    return EXIT_OK


def _cmd_extract_hcd(args: argparse.Namespace) -> int:
    res = extract_hcd.extract_hcd_to_files(args.input, out_hcd=args.out_hcd, out_header=args.out_header)
    _emit(
        {
            "offset": f"0x{res.offset:X}",
            "size": res.size,
            "command_count": res.command_count,
            "write_ram_count": res.write_ram_count,
            "sha256": res.sha256,
        }
    )
    return EXIT_OK


def _cmd_patch_stock(args: argparse.Namespace) -> int:
    kwargs: dict[str, Any] = {"support_no_bat": args.no_bat}
    if args.target == "gotham_316382":
        kwargs["wired_only"] = args.wired_only
    if args.stick_dz is not None:
        kwargs["stick_dz_milli"] = args.stick_dz
    if args.trigger_dz is not None:
        kwargs["trigger_dz_milli"] = args.trigger_dz
    try:
        res = stock_patcher.patch_stock_file(args.input, args.output, args.target, **kwargs)
    except stock_patcher.PatchError as exc:
        print(str(exc), file=sys.stderr)
        return EXIT_SAFETY
    _emit(
        {
            "target": res.target,
            "input_sha256": res.input_sha256,
            "output_sha256": res.output_sha256,
            "applied": res.applied,
            "skipped": res.skipped,
        }
    )
    return EXIT_OK


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(prog="suf-cli", description="Stadia Universal Firmware CLI (MIT)")
    parser.add_argument("--version", action="version", version="%(prog)s 0.5.0-alpha")
    sub = parser.add_subparsers(dest="command", required=True)

    p = sub.add_parser("detect", help="Enumerate connected Stadia/NXP/gamepad devices")
    p.add_argument("--mock", action="store_true")
    p.add_argument("--json", action="store_true")
    p.set_defaults(func=_cmd_detect)

    p = sub.add_parser("diagnose", help="Inspect device mode, HAB status, serial, and self-check")
    p.add_argument("--mock", action="store_true")
    p.add_argument("--mock-profile", default="oem", choices=["oem", "sdp_locked", "sdp_unlocked", "flashloader"])
    p.add_argument("--json", action="store_true")
    p.set_defaults(func=_cmd_diagnose)

    p = sub.add_parser("inspect", help="Parse IVT, BuildInfo, slot target, and SHA-256 of a firmware image")
    p.add_argument("image")
    p.add_argument("--json", action="store_true")
    p.add_argument("--manifest", help="Check this image against its release metadata")
    p.set_defaults(func=_cmd_inspect)

    p = sub.add_parser("backup", help="Read NOR flash region to .bin + .manifest.json")
    p.add_argument("--region", choices=["app_a", "app_b", "full", "custom"], default="app_a")
    p.add_argument("--offset", type=_parse_int_auto)
    p.add_argument("--length", type=_parse_int_auto)
    p.add_argument("--out-dir", default="backups")
    p.add_argument("--serial", default=None)
    p.add_argument("--mock", action="store_true")
    p.set_defaults(func=_cmd_backup)

    p = sub.add_parser("unlock", help="Simulate unlock checks only")
    p.add_argument("--permanent", action="store_true")
    p.add_argument("--confirm", default=None)
    p.add_argument("--overrun-path", default=None)
    p.add_argument("--dry-run", action="store_true")
    p.add_argument("--mock", action="store_true")
    p.add_argument("--mock-unlocked", action="store_true")
    p.set_defaults(func=_cmd_unlock)

    p = sub.add_parser("flash", help="Validate and flash firmware to App A/B or DTCM RAM")
    p.add_argument("image")
    p.add_argument("--slot", choices=["auto", "app_a", "app_b", "dtcm_ram"], default="auto")
    p.add_argument("--serial", default=None)
    p.add_argument("--digprog", type=_parse_int_auto, default=None)
    p.add_argument("--jedec", type=_parse_int_auto, default=None)
    p.add_argument("--dry-run", action="store_true")
    p.add_argument("--mock", action="store_true")
    p.add_argument("--mock-inactive-empty", action="store_true")
    p.add_argument("--allow-protected", action="store_true")
    p.add_argument("--log", default=None)
    p.set_defaults(func=_cmd_flash)

    p = sub.add_parser("recover-slot-b", help="Set SRC_GPR7 (0x400F8038) = 2 and reboot to Slot B")
    p.add_argument("--dry-run", action="store_true")
    p.add_argument("--mock", action="store_true")
    p.set_defaults(func=_cmd_recover_slot_b)

    p = sub.add_parser("compare-backups", help="Compare two full offline backups (never authorizes writes)")
    p.add_argument("first")
    p.add_argument("second")
    p.set_defaults(func=_cmd_compare_backups)

    p = sub.add_parser("verify-manifest", help="Verify SHA-256 and sizes in a manifest file")
    p.add_argument("manifest_path")
    p.add_argument("--target", default=None)
    p.set_defaults(func=_cmd_verify_manifest)

    p = sub.add_parser("rate-probe", help="Measure HID input report polling rate and jitter")
    p.add_argument("--vid", type=_parse_int_auto, default=0x18D1)
    p.add_argument("--pid", type=_parse_int_auto, default=0x9400)
    p.add_argument("--duration", type=float, default=3.0)
    p.add_argument("--expected-hz", type=float, default=1000.0)
    p.add_argument("--mock", action="store_true")
    p.add_argument("--json", action="store_true")
    p.set_defaults(func=_cmd_rate_probe)

    p = sub.add_parser("extract-hcd", help="Extract BCM43458F .hcd patchram from local stock binary")
    p.add_argument("input")
    p.add_argument("--out-hcd", default=None)
    p.add_argument("--out-header", default=None)
    p.set_defaults(func=_cmd_extract_hcd)

    p = sub.add_parser("patch-stock", help="Apply SHA-256-verified patches to local stock firmware")
    p.add_argument("input")
    p.add_argument("--output", required=True)
    p.add_argument("--target", choices=["gotham_316382", "bruce_pvt"], required=True)
    p.add_argument("--wired-only", action="store_true")
    p.add_argument("--stick-dz", type=int, default=None)
    p.add_argument("--trigger-dz", type=int, default=None)
    p.add_argument("--no-bat", action=argparse.BooleanOptionalAction, default=False)
    p.set_defaults(func=_cmd_patch_stock)

    return parser


def main(argv: Sequence[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    if args.command in {"flash", "recover-slot-b", "backup", "unlock"} and not args.mock:
        print("Hardware operations disabled pending protocol verification.", file=sys.stderr)
        return EXIT_SAFETY
    if getattr(args, "mock", False):
        print("SIMULATION / SIMULACIÓN", file=sys.stderr)
    try:
        return int(args.func(args))
    except Exception as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return EXIT_ERROR


if __name__ == "__main__":
    raise SystemExit(main())
