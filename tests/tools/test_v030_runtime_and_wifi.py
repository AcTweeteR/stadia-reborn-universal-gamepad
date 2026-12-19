# SPDX-License-Identifier: MIT
"""Tests for v0.3.0 vendor 0xF0[40..48]/0xF8, Studio BT/Audio/Wi-Fi APIs, stadiacast_proto, and ARM linkage auditor."""

from __future__ import annotations

import base64
import importlib.util
import json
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

from configurator.protocol import (  # noqa: E402
    MockConfigDevice,
    ProtocolError,
    ReportId,
    SufConfigClient,
    decode_bt_audio_diag,
    decode_info_response,
    encode_bt_audio_diag_get,
    encode_bt_clear_all,
    encode_bt_link_cmd,
    encode_bt_slot_clear,
    encode_bt_slot_switch,
    encode_info_get,
)


def _load(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    assert spec and spec.loader
    mod = importlib.util.module_from_spec(spec)
    sys.modules[name] = mod
    spec.loader.exec_module(mod)
    return mod


_srv_mod = _load("suf_studio_server_v030", STUDIO_DIR / "server.py")
_proto_mod = _load("stadiacast_proto_v030", TOOLS_DIR / "wifi-companion" / "stadiacast_proto.py")
_wg_mod = _load("suf_wifi_guard_v030", TOOLS_DIR / "wifi-companion" / "suf_wifi_guard.py")
_audit_mod = _load("arm_linkage_audit_v030", TOOLS_DIR / "diagnostics" / "arm_linkage_audit.py")


# --- 1. Vendor 0xF0[40..48] & 0xF8 round-trip + redaction ---

def test_info_telemetry_extended_and_legacy_short_packets() -> None:
    dev = MockConfigDevice()
    dev.bt_state = 6
    dev.bt_mode = 1
    dev.bt_active_slot = 1
    dev.bt_connected = True
    dev.audio_rt_state = 3
    dev.persistence_mode = 0
    dev.fault_mask = 0x05
    dev.bt_fault_count = 2

    full_pkt = dev.handle_packet(encode_info_get())
    info = decode_info_response(full_pkt)
    assert info.bt_state == 6
    assert info.bt_mode == 1
    assert info.bt_active_slot == 1
    assert info.bt_slot_valid_mask == 0b0011
    assert info.bt_connected is True
    assert info.audio_rt_state == 3
    assert info.persistence_mode == 0
    assert info.fault_mask == 0x05
    assert info.bt_fault_count == 2

    # Legacy short v0.2 packets (21 bytes and 40 bytes) must safely default.
    for cut in (21, 40):
        legacy = decode_info_response(full_pkt[:cut])
        assert legacy.bt_state == 0
        assert legacy.bt_mode == 0
        assert legacy.bt_active_slot == 0
        assert legacy.bt_slot_valid_mask == 0
        assert legacy.bt_connected is False
        assert legacy.audio_rt_state == 0
        assert legacy.persistence_mode == 0
        assert legacy.fault_mask == 0
        assert legacy.bt_fault_count == 0


def test_bt_audio_diag_0xf8_roundtrip_and_no_link_key() -> None:
    dev = MockConfigDevice()
    dev.audio_playback_missing = 7
    dev.audio_playback_dropped = 3
    dev.audio_capture_dropped = 2
    dev.audio_feedback_q16 = 0x00300123
    client = SufConfigClient(dev)

    diag = client.get_bt_audio_diag()
    assert diag["bt_slot_valid_mask"] == 0b0011
    assert len(diag["slots"]) == 4
    assert diag["slots"][0] == {
        "slot": 0,
        "valid": True,
        "addr_type": 0,
        "profile": "XINPUT",
        "addr_suffix": "A1:01",
    }
    assert diag["slots"][1]["addr_suffix"] == "B2:02"
    assert diag["audio_playback_missing"] == 7
    assert diag["audio_playback_dropped"] == 3
    assert diag["audio_capture_dropped"] == 2
    assert diag["audio_feedback_q16"] == 0x00300123
    assert "link_key" not in json.dumps(diag)

    # Switch slot 1 (valid BLE), disconnect, reconnect, clear slot 1, clear all.
    assert client.switch_bt_slot(1) == 1
    d1 = decode_bt_audio_diag(dev.handle_packet(encode_bt_audio_diag_get()))
    assert d1["bt_active_slot"] == 1
    assert d1["bt_mode"] == 1
    assert d1["bt_connected"] is True

    assert client.set_bt_link(False) is True
    assert client.get_bt_audio_diag()["bt_connected"] is False
    assert client.set_bt_link(True) is True
    assert client.get_bt_audio_diag()["bt_connected"] is True

    assert client.clear_bt_slot(1) == 1
    d2 = client.get_bt_audio_diag()
    assert d2["slots"][1]["valid"] is False
    assert d2["bt_connected"] is False

    assert client.clear_all_bt_slots() is True
    d3 = client.get_bt_audio_diag()
    assert d3["bt_slot_valid_mask"] == 0
    assert all(not s["valid"] for s in d3["slots"])

    # Invalid args rejected cleanly.
    with pytest.raises(ProtocolError):
        encode_bt_slot_switch(4)
    with pytest.raises(ProtocolError):
        encode_bt_slot_clear(-1)
    with pytest.raises(ProtocolError):
        encode_bt_link_cmd(1)  # type: ignore[arg-type]
    bad_op = bytes((ReportId.BT_AUDIO_DIAG, 0x09)) + b"\x00" * 62
    with pytest.raises(ProtocolError):
        decode_bt_audio_diag(dev.handle_packet(bad_op))
    assert encode_bt_clear_all()[0:2] == bytes((0xF8, 0x03))


# --- 2. stadiacast_proto & WifiSecurityGuard hook ---

def test_stadiacast_proto_provisioning_sni_and_wire_header2() -> None:
    assert _proto_mod.FAST_PAIR_UUID == 0xFE2C
    assert _proto_mod.SETUP_SERVICE_UUID == 0xFEA0
    assert _proto_mod.WPA2_AUTH_PSK == 7
    assert _proto_mod.WPA2_CIPHER_AES == 4
    assert _proto_mod.CLEARCUT_SNI == "play.googleapis.com"

    valid_enc = base64.b64encode(b"\xAB" * 256).decode("ascii")
    valid_payload = {
        "ssid": "LocalControllerNet",
        "wpa_auth": 7,
        "wpa_cipher": 4,
        "enc_passwd": valid_enc,
    }
    assert _proto_mod.validate_ble_provisioning_payload(valid_payload) == []
    assert _wg_mod.validate_provisioning_envelope(valid_payload) == []

    # Reject plaintext password, WPA3, PMF, bad cipher, bad base64 length.
    bad_plaintext = dict(valid_payload, password="secret")
    assert any("plaintext" in e.lower() for e in _proto_mod.validate_ble_provisioning_payload(bad_plaintext))
    bad_wpa3 = dict(valid_payload, wpa_auth=8, pmf_required=True)
    errs = _proto_mod.validate_ble_provisioning_payload(bad_wpa3)
    assert any("wpa_auth" in e for e in errs)
    assert any("pmf_required" in e for e in errs)
    bad_len = dict(valid_payload, enc_passwd=base64.b64encode(b"\x01" * 128).decode("ascii"))
    assert any("256" in e for e in _proto_mod.validate_ble_provisioning_payload(bad_len))

    # Clearcut TLS SNI suppression.
    assert _proto_mod.check_clearcut_tls_sni("play.googleapis.com") == "fail_fast_tls_alert"
    assert _proto_mod.check_clearcut_tls_sni("PLAY.GOOGLEAPIS.COM.") == "fail_fast_tls_alert"
    assert _proto_mod.check_clearcut_tls_sni("192.168.2.1") == "allow_local"

    # Real wire framing with an opaque body. Test the old synthetic decoder separately.
    delta_payload = bytes((0, 4, 1, 3))  # field 0 -> +2, field 1 -> -2 (zigzag)
    with pytest.raises(ValueError):
        _proto_mod.parse_wire_header2(struct.pack(">BBHHH", 2, 1, 0, 42, len(delta_payload)) + delta_payload)
    frame = bytes.fromhex("00 00 74 00 0c 00 00 00") + delta_payload
    for bad in (frame+b"x", frame[:-1], b"\x10"+frame[1:], bytes.fromhex("00 00 00 00 08 00 00 00")):
        with pytest.raises(ValueError):
            _proto_mod.parse_wire_header2(bad)
    hdr = _proto_mod.parse_wire_header2(frame)
    assert hdr["version"] == 0
    assert hdr["message_id"] == 0x74
    assert hdr["payload"] == delta_payload
    decoded = _proto_mod.decode_synthetic_delta(hdr["payload"])
    assert decoded["fields"] == {"0": 2, "1": -2}
    assert decoded["count"] == 2

    with pytest.raises(ValueError):
        _proto_mod.parse_wire_header2(frame[:5])
    with pytest.raises(ValueError):
        _proto_mod.parse_wire_header2(struct.pack(">BBHHH", 1, 1, 0, 1, 0))
    with pytest.raises(ValueError):
        _proto_mod.parse_wire_header2(struct.pack(">BBHHH", 2, 1, 0, 1, 99))
    with pytest.raises(ValueError):
        _proto_mod.decode_synthetic_delta(bytes((40, 1)))  # field_id > 31
    with pytest.raises(ValueError):
        _proto_mod.decode_synthetic_delta(bytes((0x80, 0x80, 0x80, 0x80, 0x80, 0x01)))


# --- 3. SUF Studio v0.3.0 endpoints ---

def test_studio_v030_bt_audio_and_wifi_frame_endpoints(tmp_path: Path) -> None:
    app = _srv_mod.create_app(mock=True, log_path=tmp_path / "hist.jsonl", backup_dir=tmp_path / "backups")
    client = TestClient(app, base_url="http://127.0.0.1", headers={"X-SUF-Studio": "1"})

    health = client.get("/api/health").json()
    assert health["version"] == "0.5.0-alpha"
    assert health["installation_allowed"] is False

    bt = client.get("/api/bt/status").json()
    assert bt["storage_mode"] == "volatile_ram"
    assert bt["mock_mode"] is True
    assert len(bt["slots"]) == 4
    assert "link_key" not in json.dumps(bt)

    sw = client.post("/api/bt/slot/switch", json={"slot": 1}).json()
    assert sw["bt_active_slot"] == 1
    assert sw["bt_connected"] is True

    dc = client.post("/api/bt/link", json={"action": "disconnect"}).json()
    assert dc["bt_connected"] is False
    rc = client.post("/api/bt/link", json={"action": "reconnect"}).json()
    assert rc["bt_connected"] is True
    assert client.post("/api/bt/link", json={"action": "pair"}).status_code == 400

    assert client.post("/api/bt/slot/clear", json={}).status_code == 400
    cl1 = client.post("/api/bt/slot/clear", json={"slot": 1}).json()
    assert cl1["slots"][1]["valid"] is False
    cla = client.post("/api/bt/slot/clear", json={"all": True}).json()
    assert cla["bt_slot_valid_mask"] == 0

    aud = client.get("/api/audio/telemetry").json()
    assert aud["hw_verified"] is False
    assert aud["mic_muted"] is True
    assert aud["usb_uac_enabled"] is False
    assert aud["mock_mode"] is True
    assert "feedback_q16" in aud

    # Wi-Fi frame validator (valid BLE envelope + invalid + WireHeader2 hex + SNI)
    enc = base64.b64encode(b"\x55" * 256).decode("ascii")
    ok_res = client.post(
        "/api/wifi-guard/validate-frame",
        json={
            "payload": {"ssid": "StadiaLAN", "wpa_auth": 7, "wpa_cipher": 4, "enc_passwd": enc},
            "sni": "play.googleapis.com",
        },
    ).json()
    assert ok_res["valid"] is True
    assert ok_res["sni_action"] == "fail_fast_tls_alert"

    bad_res = client.post(
        "/api/wifi-guard/validate-frame",
        json={"payload": {"ssid": "StadiaLAN", "wpa_auth": 7, "wpa_cipher": 4, "password": "oops"}},
    ).json()
    assert bad_res["valid"] is False
    assert bad_res["errors"]

    frame_hex = "00 00 66 00 0a 00 00 00 ff ff"
    hex_res = client.post("/api/wifi-guard/validate-frame", json={"frame_hex": frame_hex}).json()
    assert hex_res["valid"] is True
    assert hex_res["header"]["message_id"] == 0x66
    assert hex_res["payload_decoded"] is False and "delta" not in hex_res

    assert client.post("/api/wifi-guard/validate-frame", json={}).status_code == 400

    # Diagnostic-only mode keeps /api/wifi-guard/validate-frame open but blocks BT/audio endpoints.
    diag_app = _srv_mod.create_app(mock=False, log_path=tmp_path / "diag.jsonl")
    diag_client = TestClient(diag_app, base_url="http://127.0.0.1", headers={"X-SUF-Studio": "1"})
    assert diag_client.post("/api/wifi-guard/validate-frame", json={"frame_hex": frame_hex}).status_code == 200
    assert diag_client.get("/api/bt/status").status_code == 403
    assert diag_client.get("/api/audio/telemetry").status_code == 403


# --- 4. ARM linkage & reachability auditor ---

def test_arm_linkage_audit_check() -> None:
    report = _audit_mod.run_audit()
    assert report["check_ok"] is True, report["check_failures"]
    by_name = {e["name"]: e for e in report["elfs"]}
    assert set(by_name) == {
        "suf-ram",
        "suf-xip",
        "suf-ram-integ",
        "suf-xip-integ",
        "suf-ram-minimal",
        "suf-xip-minimal",
    }
    assert all(e["present"] for e in by_name.values())
    assert by_name["suf-xip"]["missing_required_symbols"] == []
    assert by_name["suf-xip-integ"]["missing_required_symbols"] == []
    assert by_name["suf-xip"]["modules"]["runtime"]["status"] == "reachable"
    assert by_name["suf-xip"]["modules"]["bt_runtime"]["status"] == "reachable"
    assert by_name["suf-xip"]["modules"]["audio_runtime"]["status"] == "reachable"
    assert by_name["suf-xip-integ"]["modules"]["audio_device"]["status"] == "reachable"


def test_build_macos_bundles_wifi_modules() -> None:
    src = (REPO_ROOT / "tools" / "suf-studio" / "build_macos.py").read_text(encoding="utf-8")
    assert "wifi-companion/suf_wifi_guard.py" in src
    assert "wifi-companion/stadiacast_proto.py" in src


def test_audit_follows_nested_tables_and_stops_at_boundaries():
    # Table B references A (cycle). The unrelated callback after B must stay unreachable.
    words = {16: 32, 32: 16, 36: 65, 40: 69}
    assert _audit_mod._table_targets(
        {16}, {16: 4, 32: 8, 40: 4}, words.get, {64: "submit", 68: "orphan"}
    ) == {"submit"}


def test_audit_requires_all_variants_and_rejects_mismatched_images(tmp_path):
    import shutil
    name = "suf-ram-integ"
    for suffix in (".elf", ".elf.map", ".bin"):
        shutil.copyfile(_audit_mod.BUILD_DIR / (name + suffix), tmp_path / (name + suffix))
    image = tmp_path / (name + ".bin")
    content = bytearray(image.read_bytes())
    content[-1] ^= 1
    image.write_bytes(content)
    report = _audit_mod.run_audit(build_dir=tmp_path)
    assert not report["check_ok"]
    assert "suf-ram-integ: binary missing or different from ELF" in report["check_failures"]
    assert "suf-ram-minimal: ELF missing" in report["check_failures"]
    assert "suf-xip-minimal: ELF missing" in report["check_failures"]
