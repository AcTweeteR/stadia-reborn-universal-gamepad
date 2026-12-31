# SPDX-License-Identifier: MIT
"""Tests for SUF Configurator protocol, SUF Studio FastAPI app, and WifiSecurityGuard."""

from __future__ import annotations

import base64
import importlib.util
import json
import re
import struct
import sys
from pathlib import Path

import pytest
from fastapi.testclient import TestClient

REPO_ROOT = Path(__file__).resolve().parents[2]
TOOLS_DIR = REPO_ROOT / "tools"
STUDIO_DIR = TOOLS_DIR / "suf-studio"
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

from configurator import (  # noqa: E402
    MockConfigDevice,
    ProtocolError,
    ReportId,
    SufConfig,
    SufConfigClient,
    decode_hw_options_response,
    decode_info_response,
    decode_persist_response,
    decode_profile_rate_response,
    decode_reboot_response,
    decode_remap_response,
    decode_self_test_response,
    decode_stick_config_response,
    encode_hw_options_set,
    encode_info_get,
    encode_persist_factory_reset,
    encode_persist_save,
    encode_profile_rate_set,
    encode_reboot,
    encode_remap_set,
    encode_self_test,
    encode_stick_config_set,
)
from flasher.usb_ids import APP_A_ADDR  # noqa: E402

# Load hyphenated suf-studio/server.py and app.py cleanly.
_srv_spec = importlib.util.spec_from_file_location("suf_studio_server", STUDIO_DIR / "server.py")
assert _srv_spec and _srv_spec.loader
_srv_mod = importlib.util.module_from_spec(_srv_spec)
sys.modules["suf_studio_server"] = _srv_mod
_srv_spec.loader.exec_module(_srv_mod)
create_app = _srv_mod.create_app

_app_spec = importlib.util.spec_from_file_location("suf_studio_app", STUDIO_DIR / "app.py")
assert _app_spec and _app_spec.loader
_app_mod = importlib.util.module_from_spec(_app_spec)
sys.modules["suf_studio_app"] = _app_mod
_app_spec.loader.exec_module(_app_mod)

# Load wifi-companion/suf_wifi_guard.py.
_wg_spec = importlib.util.spec_from_file_location(
    "suf_wifi_guard_test", TOOLS_DIR / "wifi-companion" / "suf_wifi_guard.py"
)
assert _wg_spec and _wg_spec.loader
_wg_mod = importlib.util.module_from_spec(_wg_spec)
sys.modules["suf_wifi_guard_test"] = _wg_mod
_wg_spec.loader.exec_module(_wg_mod)
SecurityPolicyError = _wg_mod.SecurityPolicyError
WifiCompanionConfig = _wg_mod.WifiCompanionConfig
WifiSecurityGuard = _wg_mod.WifiSecurityGuard
validate_wifi_config = _wg_mod.validate_config


def _make_fake_app_a_image(size: int = 4096) -> bytes:
    buf = bytearray(size)
    # Valid Cortex-M vector table targeting App A (0x60040101).
    struct.pack_into("<2I", buf, 0, 0x20040000, APP_A_ADDR + 0x101)
    return bytes(buf)


# --- 1. Configurator binary protocol 0xF0..0xF7 ---

def test_vendor_packets_round_trip_all_ids() -> None:
    dev = MockConfigDevice()
    client = SufConfigClient(dev)

    # 0xF0 info telemetry
    info = decode_info_response(dev.handle_packet(encode_info_get()))
    assert info.fw_version == "0.9.0"
    assert info.active_profile == "XINPUT"
    assert info.poll_rate_hz == 1000
    assert info.mic_muted is True
    assert info.mic_active is False

    # 0xF1 profile + polling rate
    p_resp = dev.handle_packet(encode_profile_rate_set("DS4", 500))
    assert decode_profile_rate_response(p_resp) == ("DS4", 500)

    # 0xF2 stick/trigger config
    cfg = SufConfig(
        active_profile="DS4",
        poll_rate_hz=500,
        stick_dz_left=2200,
        stick_dz_right=1800,
        stick_dz_mode="SQUARE_IKUN",
        stick_curve="S_CURVE",
        stick_sens_left=125,
        stick_sens_right=85,
        precision_scale_pct=40,
        trig_dz_left=512,
        trig_dz_right=2048,
        stick_center=[2050, 2040, 2060, 2030],
        stick_halfspan=[1650, 1620, 1590, 1610],
        trig_idle_adc=[1750, 1730],
        trig_full_adc=[590, 570],
    )
    stick = decode_stick_config_response(dev.handle_packet(encode_stick_config_set(cfg)))
    assert stick["stick_dz_mode"] == "SQUARE_IKUN"
    assert stick["stick_curve"] == "S_CURVE"
    assert stick["stick_sens_left"] == 125
    assert stick["stick_center"] == [2050, 2040, 2060, 2030]

    # 0xF3 remap + special actions
    cfg.remap[0] = 1
    cfg.remap[1] = 0
    cfg.remap[15] = 0xFF
    cfg.assistant_short_action = "VOL_UP"
    cfg.assistant_long_action = "PRECISION"
    cfg.capture_short_action = "MIC_MUTE"
    cfg.capture_long_action = "PROFILE_CYCLE"
    remap = decode_remap_response(dev.handle_packet(encode_remap_set(cfg)))
    assert remap["remap"][0] == 1
    assert remap["remap"][15] == 0xFF
    assert remap["assistant_short_action"] == "VOL_UP"
    assert remap["capture_long_action"] == "PROFILE_CYCLE"

    # 0xF4 hw options
    cfg.haptics_intensity_pct = 70
    cfg.haptics_profile = "STRONG"
    cfg.led_mode = "REACTIVE"
    cfg.led_brightness_pct = 45
    cfg.auto_sleep_min = 30
    cfg.mic_muted = False
    with pytest.raises(ProtocolError):
        encode_hw_options_set(cfg)
    cfg.mic_muted = True
    hw = decode_hw_options_response(dev.handle_packet(encode_hw_options_set(cfg)))
    assert hw["haptics_profile"] == "STRONG"
    assert hw["led_mode"] == "REACTIVE"
    assert hw["mic_muted"] is True
    assert hw["usb_audio_enable"] is False
    assert client.get_info().mic_active is False

    # 0xF5 self-test
    assert decode_self_test_response(dev.handle_packet(encode_self_test(50000, 10000, 250, 2))) is True
    assert dev.last_self_test == {"left": 50000, "right": 10000, "duration_ms": 250, "led_pattern": 2}

    # 0xF6 save & factory reset
    assert decode_persist_response(dev.handle_packet(encode_persist_save())) == "saved"
    assert dev.saved_count == 1
    # Wrong magic rejected.
    bad_reset = bytes((ReportId.PERSIST, 0x02, 0x00, 0x00)) + b"\x00" * 60
    with pytest.raises(ProtocolError):
        decode_persist_response(dev.handle_packet(bad_reset))
    assert decode_persist_response(dev.handle_packet(encode_persist_factory_reset())) == "factory_reset"
    assert dev.factory_reset_count == 1
    assert client.read_config().active_profile == "XINPUT"
    assert client.read_config().mic_muted is True

    # 0xF7 reboot
    assert decode_reboot_response(dev.handle_packet(encode_reboot("SLOT_B_WIFI"))) == "SLOT_B_WIFI"
    assert dev.last_reboot == "SLOT_B_WIFI"
    assert decode_reboot_response(dev.handle_packet(encode_reboot("SDP_RECOVERY"))) == "SDP_RECOVERY"


def test_config_json_export_import_and_validation() -> None:
    cfg = SufConfig(
        active_profile="SWITCH_PRO",
        poll_rate_hz=250,
        stick_dz_mode="RADIAL",
        stick_curve="EXPO",
        led_mode="NIGHT",
        led_brightness_pct=20,
    )
    text = cfg.export_profile_json(name="night-switch")
    parsed = SufConfig.import_profile_json(text)
    assert parsed == cfg

    # Bad schema
    with pytest.raises(ProtocolError):
        SufConfig.import_profile_json(json.dumps({"schema": "wrong/v0", "config": {}}))
    # Out-of-range sensitivity
    bad = cfg.to_dict()
    bad["stick_sens_left"] = 250
    with pytest.raises(ProtocolError):
        SufConfig.import_profile_json(json.dumps({"schema": "suf-profile/v1", "config": bad}))
    # Invalid poll rate
    bad2 = cfg.to_dict()
    bad2["poll_rate_hz"] = 126
    with pytest.raises(ProtocolError):
        SufConfig.from_dict(bad2)
    # Boolean where int expected
    bad3 = cfg.to_dict()
    bad3["stick_dz_left"] = True
    with pytest.raises(ProtocolError):
        SufConfig.from_dict(bad3)
    # Unknown field
    bad4 = cfg.to_dict()
    bad4["rgb_rainbow"] = True
    with pytest.raises(ProtocolError):
        SufConfig.from_dict(bad4)
    # Invalid remap target
    bad5 = cfg.to_dict()
    bad5["remap"][0] = 99
    with pytest.raises(ProtocolError):
        SufConfig.from_dict(bad5)
    # Equal trigger idle/full ADC
    bad6 = cfg.to_dict()
    bad6["trig_idle_adc"] = [1000, 1740]
    bad6["trig_full_adc"] = [1000, 580]
    with pytest.raises(ProtocolError):
        SufConfig.from_dict(bad6)


def test_web_assets_are_100pct_offline() -> None:
    web_dir = STUDIO_DIR / "web"
    for fname in ("index.html", "styles.css", "app.js"):
        content = (web_dir / fname).read_text(encoding="utf-8")
        assert re.search(r"https?://", content) is None, f"External URL found in {fname}"


# --- 2. SUF Studio FastAPI endpoints ---

def test_studio_api_endpoints(tmp_path: Path) -> None:
    app = create_app(mock=True, log_path=tmp_path / "hist.jsonl", backup_dir=tmp_path / "backups")
    client = TestClient(app, base_url="http://127.0.0.1", headers={"X-SUF-Studio": "1"})

    # Index & CSP
    r = client.get("/")
    assert r.status_code == 200
    assert "SUF Studio" in r.text
    assert "default-src 'self'" in r.headers["content-security-policy"]

    # Health
    h = client.get("/api/health").json()
    assert h["status"] == "ok"
    assert h["offline"] is True
    assert h["mock_mode"] is True

    # Devices (mock)
    devs = client.get("/api/devices?mock=true").json()["devices"]
    assert len(devs) == 1
    assert devs[0]["serial_check"]["revision"] == "PVT"

    # Inspect via base64, local path, and raw octet-stream
    img = _make_fake_app_a_image()
    img_path = tmp_path / "fw_app_a.bin"
    img_path.write_bytes(img)
    r_b64 = client.post("/api/inspect", json={"content_b64": base64.b64encode(img).decode()})
    assert r_b64.status_code == 200
    assert r_b64.json()["info"]["target_slot"] == "app_a"
    r_path = client.post("/api/inspect", json={"path": str(img_path)})
    assert r_path.status_code == 400
    r_raw = client.post("/api/inspect", content=img, headers={"Content-Type": "application/octet-stream"})
    assert r_raw.status_code == 200

    # Backup dry-run + mock live
    assert client.post("/api/backup", json={"region": "app_a", "dry_run": True, "serial": "990101234567"}).json()["status"] == "dry_run"
    b_live = client.post("/api/backup", json={"region": "app_a", "dry_run": False, "serial": "990101234567"})
    assert b_live.status_code == 200
    assert Path(b_live.json()["bin"]).is_file()
    assert Path(b_live.json()["manifest"]).is_file()
    assert Path(b_live.json()["bin"]).stat().st_size == 0x7C0000

    # Unlock safety gates
    assert client.post("/api/unlock", json={"permanent": True, "dry_run": True}).status_code == 400
    assert client.post("/api/unlock", json={"permanent": True, "confirm_token": "REOPEN", "dry_run": True}).json()["status"] == "dry_run"
    assert client.post("/api/unlock", json={"permanent": True, "mock_unlocked": True, "dry_run": False}).json()["status"] == "already_unlocked"

    # Flash safety gates
    assert client.post("/api/flash", json={"content_b64": base64.b64encode(img).decode(), "dry_run": True}).json()["status"] == "dry_run"
    assert client.post("/api/flash", json={"content_b64": base64.b64encode(img).decode(), "dry_run": False}).json()["status"] == "ok"
    assert client.post("/api/flash", json={"content_b64": base64.b64encode(img).decode(), "serial": "910101234567", "dry_run": True}).status_code == 400
    assert client.post("/api/flash", json={"content_b64": base64.b64encode(img).decode(), "mock_inactive_empty": True, "dry_run": True}).status_code == 400

    # Slot B recovery
    assert client.post("/api/recover-slot-b", json={"dry_run": True}).json()["status"] == "dry_run"
    assert client.post("/api/recover-slot-b", json={"dry_run": False}).json()["status"] == "ok"

    # Config CRUD + export/import + reset
    cfg = client.get("/api/config").json()["config"]
    assert cfg["mic_muted"] is True
    cfg["active_profile"] = "STADIA"
    cfg["poll_rate_hz"] = 500
    cfg["led_mode"] = "REACTIVE"
    upd = client.put("/api/config", json={"config": cfg, "save": True})
    assert upd.status_code == 200
    assert upd.json()["config"]["active_profile"] == "STADIA"
    assert upd.json()["saved"] is True

    bad_cfg = dict(cfg, stick_sens_right=999)
    assert client.put("/api/config", json={"config": bad_cfg}).status_code == 400

    exp = client.post("/api/config/export", json={"name": "my test", "config": cfg}).json()
    assert exp["filename"] == "mytest.json"
    imp = client.post("/api/config/import", json={"json_text": exp["json_text"], "apply": True})
    assert imp.status_code == 200
    assert imp.json()["config"]["active_profile"] == "STADIA"
    assert client.post("/api/config/import", json={"json_text": "{not json"}).status_code == 400

    rst = client.post("/api/config/reset", json={}).json()
    assert rst["status"] == "factory_reset"
    assert rst["config"]["active_profile"] == "XINPUT"

    # Tests: rumble, rate-probe, selfcheck
    assert client.post("/api/test/rumble", json={"left": 30000, "right": 0, "duration_ms": 200}).json()["accepted"] is True
    rp = client.post("/api/test/rate-probe", json={"expected_hz": 1000}).json()["stats"]
    assert rp["mean_hz"] == pytest.approx(1000.0, rel=0.05)
    assert rp["dropped_count"] == 0
    assert client.post("/api/test/selfcheck", json={"profile": "suf"}).json()["result"]["ok"] is True

    # Wi-Fi Guard audit endpoint
    wg_ok = client.get("/api/wifi-guard/audit").json()
    assert wg_ok["valid"] is True
    assert "--no-capture" in wg_ok["hardened_args"]
    assert wg_ok["config_preview"]["session_token"] == "<ephemeral-csprng-hidden>"
    wg_bad = client.get("/api/wifi-guard/audit?bind_ip=0.0.0.0").json()
    assert wg_bad["valid"] is False

    # History log masks serials
    hist = client.get("/api/history?limit=50").json()["entries"]
    assert len(hist) >= 5
    raw_log = (tmp_path / "hist.simulation.jsonl").read_text(encoding="utf-8")
    assert "990101234567" not in raw_log
    assert "9901********" in raw_log


def test_app_cli_refuses_non_loopback_host(capsys) -> None:
    assert _app_mod.main(["--host", "0.0.0.0", "--no-browser"]) == 2
    with pytest.raises(SystemExit) as exc:
        _app_mod.main(["--version"])
    assert exc.value.code == 0
    assert "0.9.0-alpha" in capsys.readouterr().out


# --- 3. WifiSecurityGuard policy enforcement ---

def test_wifi_security_guard_policies() -> None:
    cfg = WifiCompanionConfig()
    assert validate_wifi_config(cfg) == []
    guard = WifiSecurityGuard(cfg)

    # Hardened stadiacast CLI flags
    args = guard.build_stadiacast_args()
    assert "--bind" in args and "192.168.2.1" in args
    assert "--no-capture" in args
    assert "--clearcut-block" in args

    # Mic starts muted; changing requires loopback + valid Bearer token
    assert guard.mic_muted is True
    with pytest.raises(PermissionError):
        guard.set_mic_muted(False, token="wrong-token")
    assert guard.set_mic_muted(False, token=cfg.session_token) is False
    assert guard.mic_muted is False

    # Bearer token + loopback enforcement on protected control paths
    assert guard.authorize_control_request("127.0.0.1", "/_rumble", cfg.session_token) is True
    assert guard.authorize_control_request("192.168.2.50", "/_rumble", cfg.session_token) is False
    assert guard.authorize_control_request("127.0.0.1", "/_rumble", None) is False
    assert guard.authorize_control_request("127.0.0.1", "/_rumble", "invalid") is False

    # Client subnet allowlist
    assert guard.is_client_allowed("192.168.2.42") is True
    assert guard.is_client_allowed("8.8.8.8") is False

    # Fail-closed DTLS fingerprint verification
    fp = "a" * 64
    assert guard.verify_dtls_fingerprint(fp, fp) is True
    assert guard.verify_dtls_fingerprint(fp, "b" * 64) is False
    assert guard.verify_dtls_fingerprint("short", "short") is False

    # Reject wildcard 0.0.0.0 bind
    with pytest.raises(SecurityPolicyError):
        validate_wifi_config(WifiCompanionConfig(bind_ip="0.0.0.0"))
    # Reject public CIDR
    with pytest.raises(SecurityPolicyError):
        validate_wifi_config(WifiCompanionConfig(bind_ip="8.8.8.1", allowed_cidr="8.8.8.0/24"))
    # Reject non-loopback control plane
    with pytest.raises(SecurityPolicyError):
        validate_wifi_config(WifiCompanionConfig(control_bind_ip="192.168.2.1"))
    # Reject disabled DTLS fingerprint check
    with pytest.raises(SecurityPolicyError):
        validate_wifi_config(WifiCompanionConfig(enforce_dtls_fingerprint=False))
    # Reject mic enabled by default
    with pytest.raises(SecurityPolicyError):
        validate_wifi_config(WifiCompanionConfig(mic_enabled_by_default=True))


def test_studio_origin_and_simulation_boundary(tmp_path):
    app = create_app(mock=True, log_path=tmp_path / "events.jsonl")
    client = TestClient(app, base_url="http://127.0.0.1:8765")
    assert client.post("/api/backup", json={}).status_code == 403
    client.headers["X-SUF-Studio"] = "1"
    for headers in ({"Origin": "https://example.org"}, {"Host": "example.org"}, {"Sec-Fetch-Site": "cross-site"}):
        assert client.post("/api/backup", headers=headers, json={}).status_code == 403
    assert client.get("/api/devices?mock=false").status_code == 409
    assert client.post("/api/unlock", json={"overrun_path": "test.py"}).status_code == 400
    assert client.post("/api/backup", json={"out_dir": "."}).status_code == 400
    assert client.post("/api/unlock", json={"dry_run": False}).status_code == 400


@pytest.mark.parametrize("route", ["flash", "recover-slot-b", "backup", "unlock", "config/reset", "test/rumble"])
def test_studio_diagnostic_only(route, tmp_path):
    app = create_app(mock=False, log_path=tmp_path / "events.jsonl")
    client = TestClient(app, base_url="http://127.0.0.1", headers={"X-SUF-Studio": "1"})
    assert client.post("/api/" + route, json={"dry_run": False}).status_code == 403


def test_corrupt_flash_readback_fails(tmp_path, monkeypatch):
    app = create_app(mock=True, log_path=tmp_path / "events.jsonl")
    client = TestClient(app, base_url="http://127.0.0.1", headers={"X-SUF-Studio": "1"})
    read = _srv_mod.FlashloaderClient.read_memory
    def corrupt(self, addr, length):
        data = read(self, addr, length)
        return data[:-1] + bytes([data[-1] ^ 1]) if addr == 0x60041000 else data
    monkeypatch.setattr(_srv_mod.FlashloaderClient, "read_memory", corrupt)
    image = base64.b64encode(_make_fake_app_a_image(8192)).decode()
    response = client.post("/api/flash", json={"content_b64": image, "dry_run": False})
    assert response.status_code == 400
    assert "Readback mismatch" in response.json()["detail"]
    assert client.post("/api/test/rumble", json={"duration_ms": 2001}).status_code == 422
    with pytest.raises(ProtocolError):
        encode_self_test(1, 1, 2001)


def test_studio_stadia_input_boundaries(tmp_path, monkeypatch):
    from diagnostics import stadia_input as si
    import hid

    def unexpected(*args):
        pytest.fail("mock must not enumerate hardware")
    monkeypatch.setattr(hid, "enumerate", unexpected)
    api = "/api/test/stadia-input"
    client = TestClient(create_app(mock=True, log_path=tmp_path/"events"), base_url="http://127.0.0.1")
    assert client.post(api, json={}).status_code == 403
    client.headers["X-SUF-Studio"] = "1"
    assert client.post(api+"?mock=false", json={}).status_code == 409
    summary = client.post(api, json={}).json()
    assert summary["reports"] == 4 and summary["ranges"]["LY"] == [1, 255]
    assert summary["buttons"] == ["A", "B", "L2", "R2", "VOL+"]
    assert summary["mock"] and not summary["installation_allowed"]
    diag = TestClient(create_app(mock=False, log_path=tmp_path/"diag"), base_url="http://127.0.0.1",
                      headers={"X-SUF-Studio": "1"})
    assert diag.post(api+"?mock=true", json={}).status_code == 409
    monkeypatch.setattr(hid, "enumerate", lambda *_: [])
    assert diag.post(api, json={}).json()["detail"] == "absent"
    row = dict(path=b"privatepath", vendor_id=0x18d1, product_id=0x9400, bus_type=1,
               usage_page=1, usage=5, serial_number="secret serial")
    monkeypatch.setattr(hid, "enumerate", lambda *_: [row])
    times = iter((0., 1., 2., 3., 8.))
    monkeypatch.setattr(si, "monotonic", lambda: next(times))
    operations = []

    class Reader:
        def open_path(self, path):
            assert path == b"privatepath"
            operations.append("open")

        def read(self, length, timeout):
            assert length == 64 and timeout == 40
            operations.append("read")
            return si.DEMO[1]

        def close(self):
            operations.append("close")

    monkeypatch.setattr(hid, "device", Reader)
    result = diag.post(api, json={"mock": True, "path": "ignored"})
    assert result.status_code == 200 and result.json()["reports"] == 3 and not result.json()["mock"]
    assert operations == ["open", "read", "read", "read", "close"]
    assert "privatepath" not in result.text and "secret serial" not in result.text


def test_stadia_input_refuses_ambiguous_or_unrelated_interfaces():
    from diagnostics.stadia_input import select_path, InputError
    row = dict(path=b"original", vendor_id=0x18d1, product_id=0x9400, bus_type=1,
               usage_page=1, usage=5)
    for wrong in (dict(usage_page=0xff00), dict(usage=4), dict(product_id=0x9401),
                  dict(vendor_id=1234), dict(bus_type=2), dict(bus_type=0), dict(path=b"")):
        with pytest.raises(InputError, match="absent"):
            select_path([row | wrong])
    with pytest.raises(InputError, match="multiple"):
        select_path([row, row | {"path": b"other"}])
    assert select_path([row, row]) == b"original"


def test_stadia_input_reports():
    from diagnostics.stadia_input import DEMO, decode, summarize, InputError
    assert decode(DEMO[0]).buttons == ()
    assert decode(DEMO[1][:-1]).buttons == ("L2", "A")
    assert decode(bytes.fromhex("03 08 ff 7f 01 02 03 04 05 06 07")).buttons[-3:] == ("VOL+", "VOL-", "PLAY")
    summary = summarize([b"", b"\x04\x55", b"\x03", DEMO[2]], mock=True)
    assert (summary["malformed"], summary["other"], summary["reports"]) == (1, 1, 1)
    assert summary["dpad"] == ["W"]
    with pytest.raises(InputError, match="empty"):
        summarize([b""], mock=True)
    with pytest.raises(InputError, match="layout"):
        summarize([b"\x03"], mock=True)


def test_mac_audio_sanitizes_results_and_omits_unknown_device_names():
    from diagnostics.mac_audio import summarize_audio
    data = {"SPAudioDataType": [{"_items": [
        {"_name": "Stadia headset PRIVADO", "coreaudio_device_transport": "coreaudio_device_type_usb",
         "coreaudio_device_input": 1, "coreaudio_device_output": "2", "coreaudio_device_srate": "48000 Hz"},
        {"_name": "PRIVADO", "coreaudio_device_transport": "USB", "coreaudio_device_input": 2},
        {"_name": "SUF USB", "coreaudio_device_srate": "unknown"},
        {"_name": "Headset PRIVADO", "coreaudio_device_transport": "coreaudio_device_type_builtin"}
    ]}]}
    result = summarize_audio(data)
    assert result["endpoints"] == [
        dict(usb=True, inputs=1, outputs=2, hz=48000),
        dict(usb=False, inputs=None, outputs=None, hz=None)]
    assert result["other_usb"] == 1 and "PRIVADO" not in str(result)
    with pytest.raises(ValueError):
        summarize_audio({})


def test_mac_audio_session_pinning_and_no_recording(tmp_path, monkeypatch):
    from diagnostics import mac_audio
    import types
    calls = []

    def profiler(cmd, **kwargs):
        calls.append(cmd)
        assert kwargs["timeout"] == 6 and "shell" not in kwargs
        return types.SimpleNamespace(stdout=b'{"SPAudioDataType": []}')

    monkeypatch.setattr(mac_audio, "sys", types.SimpleNamespace(platform="darwin"))
    monkeypatch.setattr(mac_audio.subprocess, "run", profiler)
    route = "/api/test/mac-audio"
    for simulation in (True, False):
        client = TestClient(create_app(mock=simulation, log_path=tmp_path/"audiolog"),
                            base_url="http://127.0.0.1")
        assert client.post(route, json={}).status_code == 403
        client.headers["X-SUF-Studio"] = "1"
        assert client.post(route+f"?mock={not simulation}", json={}).status_code == 409
        result = client.post(route, json={}).json()
        assert result["mock"] == simulation and not result["installation_allowed"]
        assert bool(result["endpoints"]) == simulation
        if simulation:
            assert not calls
    assert calls == [["/usr/sbin/system_profiler", "SPAudioDataType", "-json"]]


def test_studio_guided_wizard_mock_flow(tmp_path: Path) -> None:
    app = create_app(mock=True, log_path=tmp_path / "wiz.jsonl", backup_dir=tmp_path / "backups")
    client = TestClient(app, base_url="http://127.0.0.1", headers={"X-SUF-Studio": "1"})

    st = client.get("/api/wizard/state?mock=true")
    assert st.status_code == 200
    body = st.json()
    assert body["mode"] == "suf_live"
    assert body["installation_allowed"] is False
    assert body["live_telemetry"]["fw_version"] == "0.9.0"

    rb = client.post("/api/wizard/ram-boot?mock=true")
    assert rb.status_code == 200
    assert rb.json()["volatile_ram"] is True
    assert rb.json()["efuse_touched"] is False
    assert rb.json()["flash_written"] is False

    nb = client.post("/api/wizard/nor-backup?mock=true")
    assert nb.status_code == 200
    assert nb.json()["fcb_magic_ok"] is True
    assert nb.json()["hcd"]["size"] == 53450

    pr = client.post("/api/wizard/profile", json={"profile": "SWITCH_PRO", "poll_rate_hz": 1000, "mock": True})
    assert pr.status_code == 200
    assert pr.json()["profile"] == "SWITCH_PRO"
    assert pr.json()["poll_rate_hz"] == 1000

    bad_fl = client.post("/api/wizard/flash-slot-a", json={"confirm_token": "WRONG", "mock": True})
    assert bad_fl.status_code == 400

    bad_un = client.post("/api/wizard/unlock-permanent", json={"confirm_token": "NOPE", "mock": True})
    assert bad_un.status_code == 400
    ok_un = client.post("/api/wizard/unlock-permanent", json={"confirm_token": "REOPEN", "mock": True})
    assert ok_un.status_code == 200 and ok_un.json()["hab_status"] == "OPEN"

    fl = client.post("/api/wizard/flash-slot-a", json={"confirm_token": "FLASH_SLOT_A", "mock": True})
    assert fl.status_code == 200
    assert fl.json()["target_slot"] == "app_a"
    assert fl.json()["readback_verified"] is True
    assert fl.json()["hcd_injected"] is True
    assert fl.json()["bootloader_a_val_rc"] == 0
    assert fl.json()["slot_b_untouched"] is True
