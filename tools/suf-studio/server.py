# SPDX-License-Identifier: MIT
"""FastAPI local server for SUF Studio (127.0.0.1 only, 100% offline, MIT)."""

from __future__ import annotations

import base64
import binascii
import importlib.util
import json
import os
import platform
import re
import sys
import time
from pathlib import Path
from typing import Any

from fastapi import FastAPI, HTTPException, Query, Request
from fastapi.responses import FileResponse, JSONResponse
from fastapi.staticfiles import StaticFiles
from pydantic import BaseModel, Field

STUDIO_DIR = Path(__file__).resolve().parent
TOOLS_DIR = STUDIO_DIR.parent
REPO_ROOT = TOOLS_DIR.parent
WEB_DIR = STUDIO_DIR / "web"
FROZEN = bool(getattr(sys, "frozen", False))
def _frozen_state_dir() -> Path:
    if sys.platform == "darwin":
        return Path.home() / "Library" / "Application Support" / "SUF Studio"
    if sys.platform == "win32":
        base = Path(os.environ.get("LOCALAPPDATA") or (Path.home() / "AppData" / "Local"))
        return base / "SUF Studio"
    base = Path(os.environ.get("XDG_DATA_HOME") or (Path.home() / ".local" / "share"))
    return base / "SUF Studio"


STATE_DIR = _frozen_state_dir() if FROZEN else REPO_ROOT

if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

from diagnostics.mac_audio import audio_inventory  # noqa: E402
from diagnostics.stadia_input import InputError, sample_usb  # noqa: E402
from configurator.protocol import (  # noqa: E402
    AUDIO_RT_STATE_NAMES,
    BT_MODE_NAMES,
    BT_STATE_NAMES,
    BUTTON_NAMES,
    CURVE_NAMES,
    DZ_MODE_NAMES,
    HAPTICS_PROFILE_NAMES,
    LED_MODE_NAMES,
    PERSISTENCE_MODE_NAMES,
    POLL_RATES,
    PROFILE_NAMES,
    SPECIAL_ACTION_NAMES,
    MockConfigDevice,
    ProtocolError,
    SufConfig,
    SufConfigClient,
)
from diagnostics.rate_probe import compute_rate_stats, probe_hid_device  # noqa: E402
from diagnostics.selfcheck import run_selfcheck  # noqa: E402
from flasher.backup import run_backup  # noqa: E402
from flasher.flashloader import FlashloaderClient  # noqa: E402
from flasher.ram_nor import (  # noqa: E402
    backup_nor_via_ram,
    boot_suf_ram,
    find_overrun_helper,
    find_suf_vendor_device,
    flash_slot_a_via_ram,
    reboot_to_sdp_via_hid,
    run_permanent_unlock,
)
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
from flasher.transport import DeviceDetector, HidTransport, MockTransport, TransportError  # noqa: E402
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
    PID_SUF_CUSTOM,
    VID_NXP_FLASHLOADER,
    VID_NXP_SDP,
    VID_PIDCODES,
)

# Import hyphenated wifi-companion/suf_wifi_guard.py without modifying its folder.
_WIFI_GUARD_PATH = (STUDIO_DIR if FROZEN else TOOLS_DIR) / "wifi-companion" / "suf_wifi_guard.py"
_wg_spec = importlib.util.spec_from_file_location("suf_wifi_guard", _WIFI_GUARD_PATH)
if _wg_spec is None or _wg_spec.loader is None:
    raise RuntimeError(f"Unable to load {_WIFI_GUARD_PATH}")
_wg_mod = importlib.util.module_from_spec(_wg_spec)
sys.modules["suf_wifi_guard"] = _wg_mod
_wg_spec.loader.exec_module(_wg_mod)

ALLOWED_DNS_REDIRECTS = _wg_mod.ALLOWED_DNS_REDIRECTS
PROTECTED_CONTROL_PATHS = _wg_mod.PROTECTED_CONTROL_PATHS
SecurityPolicyError = _wg_mod.SecurityPolicyError
WifiCompanionConfig = _wg_mod.WifiCompanionConfig
WifiSecurityGuard = _wg_mod.WifiSecurityGuard
validate_wifi_config = _wg_mod.validate_config
validate_provisioning_envelope = _wg_mod.validate_provisioning_envelope

_STADIACAST_PROTO_PATH = (STUDIO_DIR if FROZEN else TOOLS_DIR) / "wifi-companion" / "stadiacast_proto.py"
_sp_spec = importlib.util.spec_from_file_location("stadiacast_proto", _STADIACAST_PROTO_PATH)
if _sp_spec is None or _sp_spec.loader is None:
    raise RuntimeError(f"Unable to load {_STADIACAST_PROTO_PATH}")
_sp_mod = importlib.util.module_from_spec(_sp_spec)
sys.modules["stadiacast_proto"] = _sp_mod
_sp_spec.loader.exec_module(_sp_mod)

APP_VERSION = "0.8.0-alpha"
MAX_IMAGE_BYTES = FLASH_SIZE

BACKUP_REGIONS: dict[str, tuple[int, int]] = {
    "app_a": (APP_A_ADDR - 0x60000000, APP_A_SIZE),
    "app_b": (APP_B_ADDR - 0x60000000, APP_B_SIZE),
    "full": (0, FLASH_SIZE),
}

CSP_HEADER = (
    "default-src 'self'; "
    "script-src 'self'; "
    "style-src 'self'; "
    "img-src 'self' data:; "
    "connect-src 'self'; "
    "font-src 'self'; "
    "frame-ancestors 'none'"
)


class WizardProfileRequest(BaseModel):
    profile: str = "UNIVERSAL_HID"
    poll_rate_hz: int = 1000
    mock: bool | None = None


class WizardFlashSlotARequest(BaseModel):
    confirm_token: str = ""
    auto_reboot: bool = True
    mock: bool | None = None


class WizardUnlockPermanentRequest(BaseModel):
    confirm_token: str = ""
    mock: bool | None = None


def _find_ram_image() -> Path | None:
    candidates = [
        STUDIO_DIR / "firmware" / "suf-ram-minimal.bin",
        STUDIO_DIR.parent / "firmware" / "suf-ram-minimal.bin",
        REPO_ROOT / "firmware" / "build" / "suf-ram-minimal.bin",
        REPO_ROOT / "releases" / "v0.8.0-alpha" / "suf-ram-minimal.bin",
        REPO_ROOT / "releases" / "v0.7.0-alpha" / "suf-ram-minimal.bin",
    ]
    for path in candidates:
        if path.is_file():
            return path
    return None


def _find_xip_image() -> Path | None:
    candidates = [
        STUDIO_DIR / "firmware" / "suf-xip.bin",
        STUDIO_DIR.parent / "firmware" / "suf-xip.bin",
        REPO_ROOT / "firmware" / "build" / "suf-xip.bin",
        REPO_ROOT / "releases" / "v0.8.0-alpha" / "suf-xip.bin",
        REPO_ROOT / "releases" / "v0.7.0-alpha" / "suf-xip.bin",
    ]
    for path in candidates:
        if path.is_file():
            return path
    return None


def _find_local_hcd(backup_dir: Path) -> Path | None:
    candidates = [
        backup_dir / "bcm43458f.hcd",
        REPO_ROOT / "third_party" / "stock_blobs" / "bcm43458f.hcd",
    ]
    for path in candidates:
        if path.is_file():
            return path
    return None


class BackupRequest(BaseModel):
    region: str = "app_a"
    serial: str | None = None
    out_dir: str | None = None
    dry_run: bool = True
    mock: bool | None = None


class UnlockRequest(BaseModel):
    permanent: bool = False
    confirm_token: str | None = None
    overrun_path: str | None = None
    dry_run: bool = True
    mock: bool | None = None
    mock_unlocked: bool = False


class FlashRequest(BaseModel):
    path: str | None = None
    content_b64: str | None = None
    slot: str = "auto"
    serial: str | None = None
    digprog: int | None = None
    jedec: int | None = None
    dry_run: bool = True
    mock: bool | None = None
    mock_inactive_empty: bool = False
    allow_protected: bool = False


class RecoverSlotBRequest(BaseModel):
    dry_run: bool = True
    mock: bool | None = None


class ConfigUpdateRequest(BaseModel):
    config: dict[str, Any]
    save: bool = False
    mock: bool | None = None


class ConfigResetRequest(BaseModel):
    mock: bool | None = None


class ConfigExportRequest(BaseModel):
    name: str = "suf-profile"
    config: dict[str, Any] | None = None
    mock: bool | None = None


class ConfigImportRequest(BaseModel):
    json_text: str
    apply: bool = True
    save: bool = False
    mock: bool | None = None


class RumbleTestRequest(BaseModel):
    left: int = Field(ge=0, le=65535, default=32768)
    right: int = Field(ge=0, le=65535, default=16384)
    duration_ms: int = Field(ge=0, le=2000, default=300)
    led_pattern: int = Field(ge=0, le=255, default=0)
    mock: bool | None = None


class RateProbeRequest(BaseModel):
    vid: int = 0x18D1
    pid: int = 0x9400
    duration_s: float = Field(gt=0.1, le=10.0, default=1.5)
    expected_hz: float = Field(gt=0.0, le=8000.0, default=1000.0)
    mock: bool | None = None


class SelfCheckRequest(BaseModel):
    profile: str = "oem"
    mock: bool | None = None


class BtSlotSwitchRequest(BaseModel):
    slot: int = Field(ge=0, le=3)
    mock: bool | None = None


class BtSlotClearRequest(BaseModel):
    slot: int | None = Field(default=None, ge=0, le=3)
    all: bool = False
    mock: bool | None = None


class BtLinkRequest(BaseModel):
    action: str
    mock: bool | None = None


class WifiFrameValidateRequest(BaseModel):
    payload: dict[str, Any] | None = None
    frame_hex: str | None = None
    sni: str | None = None


def _enum_name(names: tuple[str, ...], idx: int) -> str:
    return names[idx] if 0 <= idx < len(names) else f"UNKNOWN_{idx}"


def _format_bt_status(diag: dict[str, Any], is_mock: bool) -> dict[str, Any]:
    pm = int(diag["persistence_mode"])
    return {
        **diag,
        "bt_state_name": _enum_name(BT_STATE_NAMES, int(diag["bt_state"])),
        "bt_mode_name": _enum_name(BT_MODE_NAMES, int(diag["bt_mode"])),
        "audio_rt_state_name": _enum_name(AUDIO_RT_STATE_NAMES, int(diag["audio_rt_state"])),
        "storage_mode": PERSISTENCE_MODE_NAMES[pm] if 0 <= pm < len(PERSISTENCE_MODE_NAMES) else "volatile_ram",
        "mock_mode": is_mock,
    }


def _read_image_bytes(path_str: str | None, content_b64: str | None) -> tuple[bytes, str]:
    if path_str is not None or not isinstance(content_b64, str):
        raise HTTPException(400, "Upload firmware bytes. Server paths are disabled.")
    try:
        data = base64.b64decode(content_b64, validate=True)
    except (binascii.Error, ValueError) as exc:
        raise HTTPException(status_code=400, detail=f"Invalid base64 firmware payload: {exc}") from exc
    if len(data) > MAX_IMAGE_BYTES:
        raise HTTPException(status_code=413, detail=f"Image exceeds 16 MiB limit ({len(data)} bytes).")
    return data, "upload"

def _config_meta() -> dict[str, Any]:
    return {
        "profiles": list(PROFILE_NAMES),
        "poll_rates": list(POLL_RATES),
        "dz_modes": list(DZ_MODE_NAMES),
        "curves": list(CURVE_NAMES),
        "haptics_profiles": list(HAPTICS_PROFILE_NAMES),
        "led_modes": list(LED_MODE_NAMES),
        "special_actions": list(SPECIAL_ACTION_NAMES),
        "buttons": list(BUTTON_NAMES),
    }


def _read_history(log_path: Path, limit: int) -> list[dict[str, Any]]:
    if not log_path.exists():
        return []
    entries: list[dict[str, Any]] = []
    for line in log_path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = line.strip()
        if not line:
            continue
        try:
            entries.append(json.loads(line))
        except json.JSONDecodeError:
            continue
    entries.reverse()
    return entries[:limit]


def create_app(
    *,
    mock: bool = False,
    log_path: str | Path | None = None,
    backup_dir: str | Path | None = None,
) -> FastAPI:
    """Create the SUF Studio FastAPI application."""
    app = FastAPI(title="SUF Studio", version=APP_VERSION, docs_url=None, redoc_url=None)
    audit_path = Path(log_path) if log_path is not None else (STATE_DIR / "logs" / "suf_studio_history.jsonl")
    default_backup_dir = Path(backup_dir) if backup_dir is not None else (STATE_DIR / "backups")
    if mock:
        audit_path = audit_path.with_suffix(".simulation.jsonl")
    oplog = OperationLog(audit_path)
    mock_config_dev = MockConfigDevice()
    state = {"default_mock": bool(mock)}

    def use_mock(override: bool | None) -> bool:
        if override is not None and override != mock:
            raise HTTPException(409, "Restart Studio to change mode.")
        return mock

    def open_config_client(mock_mode: bool) -> tuple[SufConfigClient, Any | None]:
        if mock_mode:
            return SufConfigClient(mock_config_dev), None
        tx = HidTransport(VID_PIDCODES, PID_SUF_CUSTOM)
        try:
            tx.open()
        except TransportError as exc:
            raise HTTPException(
                status_code=503,
                detail=f"SUF controller ({VID_PIDCODES:04X}:{PID_SUF_CUSTOM:04X}) not connected: {exc}",
            ) from exc
        return SufConfigClient(tx), tx

    def open_sdp(mock_mode: bool, profile: str) -> tuple[SdpClient, Any]:
        tx = MockTransport(profile=profile) if mock_mode else HidTransport(VID_NXP_SDP, PID_NXP_SDP)
        try:
            tx.open()
        except TransportError as exc:
            raise HTTPException(status_code=503, detail=f"SDP device unavailable: {exc}") from exc
        return SdpClient(tx), tx

    def open_flashloader(
        mock_mode: bool,
        *,
        serial: str = "990101234567",
        digprog: int = EXPECTED_DIGPROG_VALUE,
        jedec_id: int = 0x17EF,
        inactive_empty: bool = False,
    ) -> tuple[FlashloaderClient, Any]:
        if mock_mode:
            tx: Any = MockTransport(
                profile="flashloader",
                serial=serial,
                digprog=digprog,
                jedec_id=jedec_id,
                inactive_empty=inactive_empty,
            )
        else:
            tx = HidTransport(VID_NXP_FLASHLOADER, PID_NXP_FLASHLOADER)
        try:
            tx.open()
        except TransportError as exc:
            raise HTTPException(status_code=503, detail=f"Flashloader device unavailable: {exc}") from exc
        return FlashloaderClient(tx), tx

    @app.middleware("http")
    async def security_headers(request: Request, call_next: Any) -> Any:
        host = request.headers.get("host", "")
        if not re.fullmatch(r"(127[.]0[.]0[.]1|localhost|\[::1\])(:[0-9]{1,5})?", host):
            return JSONResponse({"detail": "Invalid host"}, 403)
        if request.headers.get("origin", f"http://{host}") != f"http://{host}":
            return JSONResponse({"detail": "Invalid origin"}, 403)
        if request.headers.get("sec-fetch-site", "none") not in {"same-origin", "none"}:
            return JSONResponse({"detail": "Cross-site request"}, 403)
        if request.method not in {"GET", "HEAD"}:
            if request.headers.get("x-suf-studio") != "1":
                return JSONResponse({"detail": "Missing Studio header"}, 403)
            length = request.headers.get("content-length", "")
            if "transfer-encoding" in request.headers or not re.fullmatch("[0-9]{1,8}", length) or int(length) > 24 * 1024**2:
                return JSONResponse({"detail": "Invalid body length"}, 413)
        if not mock and request.url.path.startswith("/api/") and request.url.path not in {
            "/api/health", "/api/devices", "/api/history", "/api/wifi-guard/audit",
            "/api/wifi-guard/validate-frame", "/api/inspect", "/api/test/selfcheck", "/api/test/stadia-input",
            "/api/test/mac-audio", "/api/wizard/state", "/api/wizard/ram-boot", "/api/wizard/nor-backup",
            "/api/wizard/profile",
        }:
            return JSONResponse({"detail": "Solo diagnóstico / Diagnostics only. Restart with --mock for simulation."}, 403)
        response = await call_next(request)
        response.headers["Cache-Control"] = "no-store"
        response.headers["Content-Security-Policy"] = CSP_HEADER
        response.headers["X-Content-Type-Options"] = "nosniff"
        response.headers["Referrer-Policy"] = "no-referrer"
        return response

    @app.get("/api/health")
    def health() -> dict[str, Any]:
        sys_name = platform.system()
        machine = platform.machine()
        return {
            "status": "ok",
            "version": APP_VERSION,
            "platform": sys_name,
            "machine": machine,
            "is_macos_arm64": sys_name == "Darwin" and machine == "arm64",
            "mock_mode": state["default_mock"],
            "has_hidapi": importlib.util.find_spec("hid") is not None,
            "has_webview": importlib.util.find_spec("webview") is not None,
            "bind_policy": "127.0.0.1-only",
            "offline": True,
            "installation_allowed": False,
        }

    @app.get("/api/devices")
    def devices(mock_q: bool | None = Query(default=None, alias="mock")) -> dict[str, Any]:
        is_mock = use_mock(mock_q)
        warnings: list[str] = []
        if is_mock:
            found = [MockTransport(profile="oem").detected_device()]
        else:
            try:
                found = DeviceDetector().enumerate()
            except Exception as exc:
                found = []
                warnings.append(f"HID enumeration unavailable: {exc}")
        serialized = []
        for dev in found:
            item = to_jsonable(dev)
            item["vid_pid"] = dev.vid_pid
            item["serial_check"] = to_jsonable(classify_serial(dev.serial))
            serialized.append(item)
        return {"devices": serialized, "mock": is_mock, "warnings": warnings}

    @app.post("/api/inspect")
    async def inspect_image(request: Request) -> dict[str, Any]:
        ctype = request.headers.get("content-type", "")
        source = "upload"
        if "application/octet-stream" in ctype:
            data = await request.body()
            if len(data) > MAX_IMAGE_BYTES:
                raise HTTPException(status_code=413, detail=f"Image exceeds 16 MiB limit ({len(data)} bytes).")
        else:
            try:
                body = await request.json()
            except Exception as exc:
                raise HTTPException(status_code=400, detail=f"Expected JSON or octet-stream body: {exc}") from exc
            if not isinstance(body, dict):
                raise HTTPException(status_code=400, detail="Expected JSON object.")
            data, source = _read_image_bytes(body.get("path"), body.get("content_b64"))
        info = inspect_firmware_image(data)
        oplog.record("inspect", "ok" if info.size_ok and not info.errors else "warn", source=source, sha256=info.sha256, size=info.size)
        return {"source": source, "info": to_jsonable(info)}

    @app.post("/api/backup")
    def backup(req: BackupRequest) -> dict[str, Any]:
        if req.region not in BACKUP_REGIONS:
            raise HTTPException(status_code=400, detail=f"Unknown backup region {req.region!r}.")
        offset, length = BACKUP_REGIONS[req.region]
        is_mock = use_mock(req.mock)
        if req.out_dir is not None:
            raise HTTPException(400, "Server paths disabled.")
        out_dir = default_backup_dir / "simulation"
        if req.dry_run:
            res = {
                "status": "dry_run",
                "region": req.region,
                "offset": f"0x{offset:06X}",
                "length": length,
                "out_dir": str(out_dir),
                "mock": is_mock,
            }
            oplog.record("backup", "dry_run", region=req.region, length=length, serial=req.serial or "")
            return res

        client, tx = open_flashloader(is_mock, serial=req.serial or "990101234567")
        try:
            bin_path, man_path = run_backup(
                client,
                offset,
                length,
                out_dir,
                region_name=req.region,
                serial=req.serial,
            )
        finally:
            tx.close()
        oplog.record("backup", "ok", region=req.region, file=bin_path.name, serial=req.serial or "")
        return {
            "status": "ok",
            "region": req.region,
            "bin": str(bin_path),
            "manifest": str(man_path),
            "length": length,
            "mock": is_mock,
        }

    @app.post("/api/unlock")
    def unlock(req: UnlockRequest) -> dict[str, Any]:
        is_mock = use_mock(req.mock)
        if req.overrun_path is not None:
            raise HTTPException(400, "External scripts disabled.")
        profile = "sdp_unlocked" if req.mock_unlocked else "sdp_locked"
        sdp, tx = open_sdp(is_mock, profile)
        try:
            res = run_unlock(
                sdp,
                permanent=req.permanent,
                confirm_token=req.confirm_token,
                overrun_script=req.overrun_path,
                dry_run=req.dry_run,
            )
        except SafetyError as exc:
            oplog.record("unlock", "blocked", permanent=req.permanent, error=str(exc))
            raise HTTPException(status_code=400, detail=str(exc)) from exc
        except FileNotFoundError as exc:
            oplog.record("unlock", "missing_helper", permanent=req.permanent, error=str(exc))
            raise HTTPException(status_code=404, detail=str(exc)) from exc
        finally:
            tx.close()
        status = "already_unlocked" if res.already_unlocked else ("dry_run" if res.dry_run else "ok")
        oplog.record("unlock", status, mode=res.mode, hab_before=f"0x{res.hab_before:08X}")
        return {"status": status, "result": to_jsonable(res), "mock": is_mock}

    @app.post("/api/flash")
    def flash(req: FlashRequest) -> dict[str, Any]:
        data, source = _read_image_bytes(req.path, req.content_b64)
        info = inspect_firmware_image(data)
        if not info.size_ok or info.errors or req.allow_protected:
            msg = "; ".join(info.errors) or "Firmware image size exceeds slot limit."
            oplog.record("flash", "blocked", error=msg, sha256=info.sha256)
            raise HTTPException(status_code=400, detail=msg)

        if req.slot not in {"auto", "app_a", "app_b", "dtcm_ram"}:
            raise HTTPException(status_code=400, detail=f"Invalid slot {req.slot!r}.")
        target_slot = info.target_slot if req.slot == "auto" else req.slot
        if target_slot not in {"app_a", "app_b", "dtcm_ram"}:
            raise HTTPException(status_code=400, detail=f"Cannot determine valid target slot (got {target_slot!r}).")
        if req.slot != "auto" and info.target_slot != req.slot:
            raise HTTPException(
                status_code=400,
                detail=f"Slot mismatch: image targets {info.target_slot!r}, requested {req.slot!r}.",
            )

        is_mock = use_mock(req.mock)
        serial = req.serial or ("990101234567" if is_mock else None)
        client, tx = open_flashloader(
            is_mock,
            serial=serial or "990101234567",
            digprog=req.digprog if req.digprog is not None else EXPECTED_DIGPROG_VALUE,
            jedec_id=req.jedec if req.jedec is not None else 0x17EF,
            inactive_empty=req.mock_inactive_empty,
        )
        try:
            digprog = req.digprog if req.digprog is not None else client.read_digprog()
            jedec_id = req.jedec if req.jedec is not None else (tx.jedec_id if isinstance(tx, MockTransport) else None)
            hw = validate_hardware(digprog, jedec_id, serial)
            if not hw.allowed:
                oplog.record("flash", "blocked", serial=serial or "", errors=hw.errors)
                raise HTTPException(status_code=400, detail="; ".join(hw.errors))

            if target_slot in {"app_a", "app_b"}:
                addr = APP_A_ADDR if target_slot == "app_a" else APP_B_ADDR
                inactive_addr = APP_B_ADDR if target_slot == "app_a" else APP_A_ADDR
                inactive_name = "app_b" if target_slot == "app_a" else "app_a"
                validate_write_range(addr, len(data), allow_protected=req.allow_protected)
                check_inactive_slot_nonempty(client.read_memory(inactive_addr, 8), inactive_name)
                if not req.dry_run:
                    erase_len = (len(data) + 4095) & ~4095
                    client.flash_erase_region(addr, erase_len, allow_protected=req.allow_protected)
                    client.write_memory(addr, data, allow_protected=req.allow_protected)
            else:
                addr = DTCM_BASE
                if not req.dry_run:
                    client.write_memory(addr, data, guard_nor=False)
            if not req.dry_run:
                client.verify_memory(addr, data)
        except SafetyError as exc:
            oplog.record("flash", "safety_error", error=str(exc), serial=serial or "")
            raise HTTPException(status_code=400, detail=str(exc)) from exc
        finally:
            tx.close()

        status = "dry_run" if req.dry_run else "ok"
        oplog.record("flash", status, slot=target_slot, addr=f"0x{addr:08X}", size=len(data), sha256=info.sha256, serial=serial or "", source=source)
        return {
            "status": status,
            "slot": target_slot,
            "addr": f"0x{addr:08X}",
            "size": len(data),
            "sha256": info.sha256,
            "warnings": hw.warnings,
            "mock": is_mock,
        }

    @app.post("/api/recover-slot-b")
    def recover_slot_b(req: RecoverSlotBRequest) -> dict[str, Any]:
        is_mock = use_mock(req.mock)
        if req.dry_run:
            oplog.record("recover_slot_b", "dry_run")
            return {"status": "dry_run", "action": "write SRC_GPR7 (0x400F8038) = 2 and Reset", "mock": is_mock}
        client, tx = open_flashloader(is_mock)
        try:
            client.switch_to_slot_b()
        finally:
            tx.close()
        oplog.record("recover_slot_b", "ok")
        return {"status": "ok", "action": "switched_to_slot_b", "mock": is_mock}

    @app.get("/api/config")
    def get_config(mock_q: bool | None = Query(default=None, alias="mock")) -> dict[str, Any]:
        is_mock = use_mock(mock_q)
        client, tx = open_config_client(is_mock)
        try:
            cfg = client.read_config()
            info = client.get_info()
        except (ProtocolError, TransportError) as exc:
            raise HTTPException(status_code=502, detail=str(exc)) from exc
        finally:
            if tx is not None:
                tx.close()
        return {"config": cfg.to_dict(), "telemetry": to_jsonable(info), "mock": is_mock, "meta": _config_meta()}

    @app.put("/api/config")
    def put_config(req: ConfigUpdateRequest) -> dict[str, Any]:
        try:
            cfg = SufConfig.from_dict(req.config)
        except ProtocolError as exc:
            raise HTTPException(status_code=400, detail=str(exc)) from exc
        is_mock = use_mock(req.mock)
        client, tx = open_config_client(is_mock)
        try:
            updated = client.write_config(cfg, save=req.save)
            info = client.get_info()
        except (ProtocolError, TransportError) as exc:
            raise HTTPException(status_code=502, detail=str(exc)) from exc
        finally:
            if tx is not None:
                tx.close()
        oplog.record("config_update", "ok", profile=updated.active_profile, poll_rate_hz=updated.poll_rate_hz, saved=req.save)
        return {"config": updated.to_dict(), "telemetry": to_jsonable(info), "saved": req.save, "mock": is_mock}

    @app.post("/api/config/reset")
    def reset_config(req: ConfigResetRequest) -> dict[str, Any]:
        is_mock = use_mock(req.mock)
        client, tx = open_config_client(is_mock)
        try:
            action = client.factory_reset()
            cfg = client.read_config()
            info = client.get_info()
        except (ProtocolError, TransportError) as exc:
            raise HTTPException(status_code=502, detail=str(exc)) from exc
        finally:
            if tx is not None:
                tx.close()
        oplog.record("config_reset", "ok", result=action)
        return {"status": action, "config": cfg.to_dict(), "telemetry": to_jsonable(info), "mock": is_mock}

    @app.post("/api/config/export")
    def export_config(req: ConfigExportRequest) -> dict[str, Any]:
        try:
            if req.config is not None:
                cfg = SufConfig.from_dict(req.config)
            else:
                client, tx = open_config_client(use_mock(req.mock))
                try:
                    cfg = client.read_config()
                finally:
                    if tx is not None:
                        tx.close()
        except ProtocolError as exc:
            raise HTTPException(status_code=400, detail=str(exc)) from exc
        safe_name = "".join(ch for ch in req.name if ch.isalnum() or ch in "-_") or "suf-profile"
        return {"filename": f"{safe_name}.json", "json_text": cfg.export_profile_json(name=safe_name)}

    @app.post("/api/config/import")
    def import_config(req: ConfigImportRequest) -> dict[str, Any]:
        try:
            cfg = SufConfig.import_profile_json(req.json_text)
        except ProtocolError as exc:
            raise HTTPException(status_code=400, detail=str(exc)) from exc
        applied = False
        if req.apply:
            client, tx = open_config_client(use_mock(req.mock))
            try:
                cfg = client.write_config(cfg, save=req.save)
                applied = True
            except (ProtocolError, TransportError) as exc:
                raise HTTPException(status_code=502, detail=str(exc)) from exc
            finally:
                if tx is not None:
                    tx.close()
        oplog.record("config_import", "ok", applied=applied, saved=req.save)
        return {"config": cfg.to_dict(), "applied": applied, "saved": req.save}

    @app.post("/api/test/mac-audio")
    def mac_audio(mock_q: bool | None = Query(default=None, alias="mock")) -> dict[str, Any]:
        try:
            return audio_inventory(mock=use_mock(mock_q))
        except RuntimeError:
            raise HTTPException(status_code=503, detail="unavailable") from None

    @app.post("/api/test/stadia-input")
    def stadia_input(mock_q: bool | None = Query(default=None, alias="mock")) -> dict[str, Any]:
        # Source is pinned to this session. The client cannot choose a path, duration or VID.
        try:
            return sample_usb(mock=use_mock(mock_q))
        except InputError as exc:
            raise HTTPException(status_code=409, detail=str(exc)) from None
        except OSError:
            raise HTTPException(status_code=503, detail="unavailable") from None

    @app.post("/api/test/rumble")
    def test_rumble(req: RumbleTestRequest) -> dict[str, Any]:
        is_mock = use_mock(req.mock)
        client, tx = open_config_client(is_mock)
        try:
            accepted = client.self_test(req.left, req.right, req.duration_ms, req.led_pattern)
        except (ProtocolError, TransportError) as exc:
            raise HTTPException(status_code=502, detail=str(exc)) from exc
        finally:
            if tx is not None:
                tx.close()
        oplog.record("test_rumble", "ok" if accepted else "rejected", left=req.left, right=req.right, duration_ms=req.duration_ms)
        return {"accepted": accepted, "left": req.left, "right": req.right, "duration_ms": req.duration_ms, "mock": is_mock}

    @app.post("/api/test/rate-probe")
    def test_rate_probe(req: RateProbeRequest) -> dict[str, Any]:
        is_mock = use_mock(req.mock)
        if is_mock:
            period_ns = int(1_000_000_000 / req.expected_hz)
            start = time.monotonic_ns()
            ts = [start + i * period_ns for i in range(120)]
            stats = compute_rate_stats(ts, expected_hz=req.expected_hz)
        else:
            try:
                stats = probe_hid_device(req.vid, req.pid, duration_s=req.duration_s, expected_hz=req.expected_hz)
            except Exception as exc:
                raise HTTPException(status_code=503, detail=f"Rate probe failed: {exc}") from exc
        oplog.record("rate_probe", "ok", mean_hz=round(stats.mean_hz, 2), dropped=stats.dropped_count)
        return {"stats": to_jsonable(stats), "mock": is_mock}

    @app.post("/api/test/selfcheck")
    def test_selfcheck(req: SelfCheckRequest) -> dict[str, Any]:
        is_mock = use_mock(req.mock)
        try:
            res = run_selfcheck(req.profile, mock=is_mock)
        except ValueError as exc:
            raise HTTPException(status_code=400, detail=str(exc)) from exc
        except Exception as exc:
            raise HTTPException(status_code=503, detail=f"Self-check failed: {exc}") from exc
        oplog.record("selfcheck", "ok" if res.ok else "fail", profile=req.profile)
        return {"result": to_jsonable(res), "mock": is_mock}

    @app.get("/api/wifi-guard/audit")
    def wifi_guard_audit(
        bind_ip: str = "192.168.2.1",
        allowed_cidr: str = "192.168.2.0/24",
        control_bind_ip: str = "127.0.0.1",
        control_port: int = 18443,
        enforce_dtls_fingerprint: bool = True,
        mic_enabled_by_default: bool = False,
        allow_cleartext_captures: bool = False,
    ) -> dict[str, Any]:
        cfg = WifiCompanionConfig(
            bind_ip=bind_ip,
            allowed_cidr=allowed_cidr,
            control_bind_ip=control_bind_ip,
            control_port=control_port,
            enforce_dtls_fingerprint=enforce_dtls_fingerprint,
            mic_enabled_by_default=mic_enabled_by_default,
            allow_cleartext_captures=allow_cleartext_captures,
        )
        try:
            warnings = validate_wifi_config(cfg)
            guard = WifiSecurityGuard(cfg)
            args = guard.build_stadiacast_args()
            return {
                "valid": True,
                "warnings": warnings,
                "error": None,
                "hardened_args": args,
                "protected_paths": sorted(PROTECTED_CONTROL_PATHS),
                "allowed_dns_redirects": sorted(ALLOWED_DNS_REDIRECTS),
                "config_preview": {
                    "bind_ip": cfg.bind_ip,
                    "allowed_cidr": cfg.allowed_cidr,
                    "control_bind_ip": cfg.control_bind_ip,
                    "control_port": cfg.control_port,
                    "enforce_dtls_fingerprint": cfg.enforce_dtls_fingerprint,
                    "mic_enabled_by_default": cfg.mic_enabled_by_default,
                    "allow_cleartext_captures": cfg.allow_cleartext_captures,
                    "session_token": "<ephemeral-csprng-hidden>",
                    "session_token_length": len(cfg.session_token),
                },
            }
        except (SecurityPolicyError, ValueError) as exc:
            return {
                "valid": False,
                "warnings": [],
                "error": str(exc),
                "hardened_args": [],
                "protected_paths": sorted(PROTECTED_CONTROL_PATHS),
                "allowed_dns_redirects": sorted(ALLOWED_DNS_REDIRECTS),
                "config_preview": {
                    "bind_ip": bind_ip,
                    "allowed_cidr": allowed_cidr,
                    "control_bind_ip": control_bind_ip,
                    "control_port": control_port,
                    "enforce_dtls_fingerprint": enforce_dtls_fingerprint,
                    "mic_enabled_by_default": mic_enabled_by_default,
                    "allow_cleartext_captures": allow_cleartext_captures,
                },
            }

    @app.get("/api/bt/status")
    def bt_status(mock_q: bool | None = Query(default=None, alias="mock")) -> dict[str, Any]:
        is_mock = use_mock(mock_q)
        client, tx = open_config_client(is_mock)
        try:
            diag = client.get_bt_audio_diag()
        except (ProtocolError, TransportError) as exc:
            raise HTTPException(status_code=502, detail=str(exc)) from exc
        finally:
            if tx is not None:
                tx.close()
        return _format_bt_status(diag, is_mock)

    @app.post("/api/bt/slot/switch")
    def bt_slot_switch(req: BtSlotSwitchRequest) -> dict[str, Any]:
        is_mock = use_mock(req.mock)
        client, tx = open_config_client(is_mock)
        try:
            client.switch_bt_slot(req.slot)
            diag = client.get_bt_audio_diag()
        except (ProtocolError, TransportError) as exc:
            raise HTTPException(status_code=502, detail=str(exc)) from exc
        finally:
            if tx is not None:
                tx.close()
        oplog.record("bt_slot_switch", "ok", slot=req.slot)
        return _format_bt_status(diag, is_mock)

    @app.post("/api/bt/slot/clear")
    def bt_slot_clear(req: BtSlotClearRequest) -> dict[str, Any]:
        if not req.all and req.slot is None:
            raise HTTPException(status_code=400, detail="Provide 'slot' (0..3) or 'all': true.")
        is_mock = use_mock(req.mock)
        client, tx = open_config_client(is_mock)
        try:
            if req.all:
                client.clear_all_bt_slots()
                oplog.record("bt_slot_clear", "ok", scope="all")
            else:
                assert req.slot is not None
                client.clear_bt_slot(req.slot)
                oplog.record("bt_slot_clear", "ok", slot=req.slot)
            diag = client.get_bt_audio_diag()
        except (ProtocolError, TransportError) as exc:
            raise HTTPException(status_code=502, detail=str(exc)) from exc
        finally:
            if tx is not None:
                tx.close()
        return _format_bt_status(diag, is_mock)

    @app.post("/api/bt/link")
    def bt_link(req: BtLinkRequest) -> dict[str, Any]:
        if req.action not in {"disconnect", "reconnect"}:
            raise HTTPException(status_code=400, detail="action must be 'disconnect' or 'reconnect'.")
        is_mock = use_mock(req.mock)
        client, tx = open_config_client(is_mock)
        try:
            client.set_bt_link(req.action == "reconnect")
            diag = client.get_bt_audio_diag()
        except (ProtocolError, TransportError) as exc:
            raise HTTPException(status_code=502, detail=str(exc)) from exc
        finally:
            if tx is not None:
                tx.close()
        oplog.record("bt_link", "ok", link_action=req.action)
        return _format_bt_status(diag, is_mock)

    @app.get("/api/audio/telemetry")
    def audio_telemetry(mock_q: bool | None = Query(default=None, alias="mock")) -> dict[str, Any]:
        is_mock = use_mock(mock_q)
        client, tx = open_config_client(is_mock)
        try:
            diag = client.get_bt_audio_diag()
            info = client.get_info()
        except (ProtocolError, TransportError) as exc:
            raise HTTPException(status_code=502, detail=str(exc)) from exc
        finally:
            if tx is not None:
                tx.close()
        return {
            "audio_rt_state": int(diag["audio_rt_state"]),
            "audio_rt_state_name": _enum_name(AUDIO_RT_STATE_NAMES, int(diag["audio_rt_state"])),
            "audio_fault_count": int(diag["audio_fault_count"]),
            "mic_muted": bool(info.mic_muted),
            "usb_uac_enabled": bool(info.usb_uac_enabled),
            "playback_missing": int(diag["audio_playback_missing"]),
            "playback_dropped": int(diag["audio_playback_dropped"]),
            "capture_dropped": int(diag["audio_capture_dropped"]),
            "feedback_q16": int(diag["audio_feedback_q16"]),
            "hw_verified": False,
            "mock_mode": is_mock,
        }

    @app.post("/api/wifi-guard/validate-frame")
    def wifi_guard_validate_frame(req: WifiFrameValidateRequest) -> dict[str, Any]:
        if req.payload is None and req.frame_hex is None:
            raise HTTPException(status_code=400, detail="Provide 'payload' (JSON object) or 'frame_hex'.")
        guard = WifiSecurityGuard(WifiCompanionConfig())
        result: dict[str, Any] = {
            "valid": True,
            "errors": [],
            "mode": None,
            "sni_action": _sp_mod.check_clearcut_tls_sni(req.sni) if req.sni is not None else None,
            "mic_muted_default": guard.mic_muted,
        }
        if req.payload is not None:
            result["mode"] = "ble_provisioning"
            errs = validate_provisioning_envelope(req.payload)
            result["errors"] = errs
            result["valid"] = not errs
        if req.frame_hex is not None:
            result["mode"] = "wire_header2" if result["mode"] is None else "both"
            cleaned = "".join(req.frame_hex.split())
            try:
                raw = bytes.fromhex(cleaned)
                hdr = _sp_mod.parse_wire_header2(raw)
                result["header"] = {k: v for k, v in hdr.items() if k != "payload"}
                result["payload_decoded"] = False
            except ValueError as exc:
                result["errors"].append(str(exc))
                result["valid"] = False
        oplog.record("wifi_validate_frame", "ok" if result["valid"] else "invalid", mode=result["mode"] or "none")
        return result

    @app.get("/api/wizard/state")
    async def wizard_state(mock_q: bool | None = Query(default=None, alias="mock")) -> dict[str, Any]:
        is_mock = use_mock(mock_q)
        ram_img = _find_ram_image()
        if is_mock:
            return {
                "mode": "suf_live",
                "serial_prefix": "9901********",
                "revision": "PVT",
                "hab_status": "OPEN",
                "overrun_available": True,
                "ram_image_available": True,
                "live_telemetry": {
                    "fw_version": "0.8.0",
                    "active_profile": mock_config_dev.config.active_profile,
                    "poll_rate_hz": mock_config_dev.config.poll_rate_hz,
                    "voltage_mv": 3920,
                    "charging": True,
                },
                "next_step": 4,
                "mock_mode": True,
                "installation_allowed": False,
            }

        vendor = find_suf_vendor_device()
        if vendor is not None:
            tel: dict[str, Any] = {
                "vid_pid": f"{int(vendor['vendor_id']):04X}:{int(vendor['product_id']):04X}",
                "product": str(vendor.get("product_string") or "SUF"),
            }
            try:
                import hid  # type: ignore

                class _PathTx:
                    def __init__(self, p: Any) -> None:
                        self.d = hid.device()
                        self.d.open_path(p)

                    def write(self, data: bytes) -> int:
                        return int(self.d.write(data))

                    def read(self, size: int, timeout_ms: int = 1000) -> bytes:
                        return bytes(self.d.read(size, timeout_ms))

                    def close(self) -> None:
                        self.d.close()

                tx = _PathTx(vendor["path"])
                try:
                    info = SufConfigClient(tx).get_info()
                    tel.update({
                        "fw_version": info.fw_version,
                        "active_profile": info.active_profile,
                        "poll_rate_hz": info.poll_rate_hz,
                        "voltage_mv": info.voltage_mv,
                        "charging": info.charging,
                    })
                finally:
                    tx.close()
            except Exception:
                pass
            return {
                "mode": "suf_live",
                "serial_prefix": None,
                "revision": None,
                "hab_status": "OPEN",
                "overrun_available": find_overrun_helper() is not None,
                "ram_image_available": ram_img is not None,
                "live_telemetry": tel,
                "next_step": 4,
                "mock_mode": False,
                "installation_allowed": False,
            }

        devices = DeviceDetector().enumerate(query_oem=False)
        mode = "none"
        serial_prefix = None
        revision = None
        hab_status = None
        next_step = 1
        for d in devices:
            if d.mode == "sdp":
                mode = "sdp"
                next_step = 3
                try:
                    with HidTransport(VID_NXP_SDP, PID_NXP_SDP) as tx:
                        hab_status = SdpClient(tx).hab_status()
                except Exception:
                    hab_status = None
                break
            if d.mode == "bootloader":
                mode = "bootloader"
                next_step = 2
                break
            if d.mode == "oem":
                mode = "oem"
                sc = classify_serial(d.serial)
                serial_prefix = f"{d.serial[:4]}********" if len(d.serial) >= 4 else None
                revision = sc.revision
                next_step = 2
                break
        return {
            "mode": mode,
            "serial_prefix": serial_prefix,
            "revision": revision,
            "hab_status": hab_status,
            "overrun_available": find_overrun_helper() is not None,
            "ram_image_available": ram_img is not None,
            "live_telemetry": None,
            "next_step": next_step,
            "mock_mode": False,
            "installation_allowed": False,
        }

    @app.post("/api/wizard/ram-boot")
    async def wizard_ram_boot(mock_q: bool | None = Query(default=None, alias="mock")) -> dict[str, Any]:
        is_mock = use_mock(mock_q)
        if is_mock:
            oplog.record("wizard_ram_boot", "mock_ok", volatile_ram=True)
            return {
                "status": "ok",
                "volatile_ram": True,
                "efuse_touched": False,
                "flash_written": False,
                "romc_ran": True,
                "digprog": "0x006C0000",
                "image": "suf-ram-minimal.bin",
                "vid_pid": "045E:02F0",
                "product": "Xbox Controller",
                "mock_mode": True,
            }
        ram_img = _find_ram_image()
        if ram_img is None:
            raise HTTPException(status_code=400, detail="suf-ram-minimal.bin not found in bundle or firmware/build.")
        try:
            res = boot_suf_ram(ram_img, auto_romc=True)
        except Exception as exc:
            oplog.record("wizard_ram_boot", "error", error=str(exc))
            raise HTTPException(status_code=400, detail=str(exc)) from exc
        oplog.record("wizard_ram_boot", "ok", volatile_ram=True, digprog=res.get("digprog"))
        res["mock_mode"] = False
        return res

    @app.post("/api/wizard/nor-backup")
    async def wizard_nor_backup(mock_q: bool | None = Query(default=None, alias="mock")) -> dict[str, Any]:
        is_mock = use_mock(mock_q)
        if is_mock:
            oplog.record("wizard_nor_backup", "mock_ok")
            return {
                "status": "ok",
                "backup_dir": str(default_backup_dir / "simulation_nor_backup"),
                "fcb_magic_ok": True,
                "ivt_magic_ok": True,
                "files": {
                    "low_256k.bin": {"offset": "0x000000", "size": 262144},
                    "bootloader_a_128k.bin": {"offset": "0x800000", "size": 131072},
                    "app_a_1m.bin": {"offset": "0x040000", "size": 1048576},
                },
                "hcd": {"size": 53450, "command_count": 228},
                "mock_mode": True,
            }
        try:
            hcd_out = default_backup_dir / "bcm43458f.hcd"
            res = backup_nor_via_ram(default_backup_dir, extract_hcd_path=hcd_out)
        except Exception as exc:
            oplog.record("wizard_nor_backup", "error", error=str(exc))
            raise HTTPException(status_code=400, detail=str(exc)) from exc
        oplog.record("wizard_nor_backup", "ok", fcb_ok=res.get("fcb_magic_ok"))
        res["mock_mode"] = False
        return res

    @app.post("/api/wizard/profile")
    async def wizard_profile(req: WizardProfileRequest) -> dict[str, Any]:
        is_mock = use_mock(req.mock)
        if req.profile not in PROFILE_NAMES or req.poll_rate_hz not in POLL_RATES:
            raise HTTPException(status_code=400, detail="Unsupported profile or polling rate.")
        if is_mock:
            mock_config_dev.config.active_profile = req.profile
            mock_config_dev.config.poll_rate_hz = req.poll_rate_hz
            return {"status": "ok", "profile": req.profile, "poll_rate_hz": req.poll_rate_hz, "mock_mode": True}
        vendor = find_suf_vendor_device()
        if vendor is None:
            raise HTTPException(status_code=400, detail="SUF RAM firmware (0xFF53) is not connected.")
        try:
            import hid  # type: ignore
            from configurator.protocol import decode_profile_rate_response, encode_profile_rate_set

            dev = hid.device()
            dev.open_path(vendor["path"])
            try:
                dev.write(encode_profile_rate_set(req.profile, req.poll_rate_hz))
                resp = bytes(dev.read(64, 1500))
                prof, rate = decode_profile_rate_response(resp)
            finally:
                dev.close()
        except Exception as exc:
            raise HTTPException(status_code=400, detail=str(exc)) from exc
        oplog.record("wizard_profile", "ok", profile=prof, poll_rate_hz=rate)
        return {"status": "ok", "profile": prof, "poll_rate_hz": rate, "mock_mode": False}

    @app.post("/api/wizard/unlock-permanent")
    async def wizard_unlock_permanent(req: WizardUnlockPermanentRequest) -> dict[str, Any]:
        if req.confirm_token != "REOPEN":
            raise HTTPException(
                status_code=400,
                detail="Confirmation token must be exact string 'REOPEN'.",
            )
        is_mock = use_mock(req.mock)
        if is_mock:
            oplog.record("wizard_unlock_permanent", "mock_ok")
            return {
                "status": "ok",
                "mode": "field_return_permanent",
                "hab_status": "OPEN",
                "efuse_touched": False,
                "mock_mode": True,
            }
        try:
            res = run_permanent_unlock(req.confirm_token)
        except FileNotFoundError as exc:
            raise HTTPException(status_code=404, detail=str(exc)) from exc
        except Exception as exc:
            oplog.record("wizard_unlock_permanent", "error", error=str(exc))
            raise HTTPException(status_code=400, detail=str(exc)) from exc
        oplog.record("wizard_unlock_permanent", res.get("status", "ok"), hab=res.get("hab_status"))
        res["mock_mode"] = False
        return res

    @app.post("/api/wizard/flash-slot-a")
    async def wizard_flash_slot_a(req: WizardFlashSlotARequest) -> dict[str, Any]:
        if req.confirm_token != "FLASH_SLOT_A":
            raise HTTPException(
                status_code=400,
                detail="Confirmation token must be exact string 'FLASH_SLOT_A'.",
            )
        is_mock = use_mock(req.mock)
        if is_mock:
            oplog.record("wizard_flash_slot_a", "mock_ok", slot="app_a")
            return {
                "status": "ok",
                "target_slot": "app_a",
                "offset": "0x040000",
                "image": "suf-xip.bin",
                "image_size": 57108,
                "sectors_erased": 28,
                "pages_programmed": 433,
                "readback_verified": True,
                "hcd_injected": True,
                "hcd_offset": "0x080000",
                "hcd_size": 53450,
                "bootloader_a_val_rc": 0,
                "rebooted": bool(req.auto_reboot),
                "slot_b_untouched": True,
                "mock_mode": True,
            }
        xip_img = _find_xip_image()
        if xip_img is None:
            raise HTTPException(status_code=400, detail="suf-xip.bin not found in bundle or firmware/build.")
        ram_img = _find_ram_image()
        hcd_path = _find_local_hcd(default_backup_dir)
        try:
            # If controller is in SDP (not yet running RAM flasher), boot suf-ram-minimal.bin automatically.
            if find_suf_vendor_device() is None and ram_img is not None:
                boot_suf_ram(ram_img, auto_romc=True)
            res = flash_slot_a_via_ram(xip_img, hcd_path=hcd_path, auto_reboot=req.auto_reboot)
        except Exception as exc:
            # If running persistent XIP (no RAM flasher callbacks), jump to SDP via 0xF7 and retry once.
            if ram_img is not None and reboot_to_sdp_via_hid(wait_s=4.0):
                try:
                    boot_suf_ram(ram_img, auto_romc=True)
                    res = flash_slot_a_via_ram(xip_img, hcd_path=hcd_path, auto_reboot=req.auto_reboot)
                except Exception as exc2:
                    oplog.record("wizard_flash_slot_a", "error", error=str(exc2))
                    raise HTTPException(status_code=400, detail=str(exc2)) from exc2
            else:
                oplog.record("wizard_flash_slot_a", "error", error=str(exc))
                raise HTTPException(status_code=400, detail=str(exc)) from exc
        oplog.record(
            "wizard_flash_slot_a",
            "ok",
            slot="app_a",
            sha256=res.get("sha256"),
            hcd_injected=res.get("hcd_injected"),
            val_rc=res.get("bootloader_a_val_rc"),
        )
        res["slot_b_untouched"] = True
        res["mock_mode"] = False
        return res

    @app.get("/api/history")
    def history(limit: int = Query(default=100, ge=1, le=500)) -> dict[str, Any]:
        return {"entries": _read_history(audit_path, limit), "log_path": str(audit_path)}

    @app.get("/")
    def index() -> Any:
        index_file = WEB_DIR / "index.html"
        if not index_file.is_file():
            return JSONResponse({"error": "web/index.html missing"}, status_code=500)
        return FileResponse(index_file)

    if WEB_DIR.is_dir():
        app.mount("/static", StaticFiles(directory=str(WEB_DIR)), name="static")

    return app


app = create_app()
