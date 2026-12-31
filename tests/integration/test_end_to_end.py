# SPDX-License-Identifier: MIT
"""Phase 8 End-to-End Automated Certification & Cross-Layer Integration Tests."""
from __future__ import annotations

import json
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))

from tools.flasher.safety import SafetyError, inspect_firmware_image, validate_write_range
from tools.flasher.usb_ids import APP_A_ADDR, DTCM_BASE, FACTORY_KVS_ADDR, FCB_ADDR

import importlib.util

def _load(name: str, rel: str):
    spec = importlib.util.spec_from_file_location(name, ROOT / rel)
    mod = importlib.util.module_from_spec(spec)
    assert spec and spec.loader
    sys.modules[name] = mod
    spec.loader.exec_module(mod)
    return mod

hygiene = _load("hygiene_check_int", "tools/firmware-builder/hygiene_check.py")
manifest_mod = _load("manifest_int", "tools/firmware-builder/manifest.py")
wifi_guard = _load("wifi_guard_int", "tools/wifi-companion/suf_wifi_guard.py")


def test_compiled_xip_and_ram_binaries_pass_flasher_inspection():
    xip_variants = ("suf-xip.bin", "suf-xip-integ.bin", "suf-xip-minimal.bin")
    ram_variants = ("suf-ram.bin", "suf-ram-integ.bin", "suf-ram-minimal.bin")

    for name in xip_variants:
        xip_path = ROOT / "firmware/build" / name
        assert xip_path.is_file(), f"{name} missing — run `make -C firmware all integ minimal`"
        xip_info = inspect_firmware_image(xip_path.read_bytes())
        assert xip_info.target_slot == "app_a"
        assert xip_info.size_ok is True
        assert xip_info.errors == []
        assert xip_info.ivt is not None and xip_info.ivt.offset == 0x600
        assert xip_info.ivt.self_addr == APP_A_ADDR + 0x600
        assert xip_info.ivt.entry == APP_A_ADDR
        assert xip_info.build_info is not None and xip_info.build_info.offset == 0x400
        assert "SUF" in (xip_info.build_info.target_hint or "")

    for name in ram_variants:
        ram_path = ROOT / "firmware/build" / name
        assert ram_path.is_file(), f"{name} missing — run `make -C firmware all integ minimal`"
        ram_info = inspect_firmware_image(ram_path.read_bytes())
        assert ram_info.target_slot == "dtcm_ram"
        assert ram_info.size_ok is True
        assert ram_info.errors == []
        assert ram_info.ivt is not None and ram_info.ivt.offset == 0x400
        assert ram_info.ivt.self_addr == DTCM_BASE + 0x400
        assert ram_info.reset_handler is not None and DTCM_BASE <= ram_info.reset_handler < DTCM_BASE + 0x20000


def test_protected_nor_regions_blocked_by_default():
    with pytest.raises(SafetyError):
        validate_write_range(FCB_ADDR, 4096)
    with pytest.raises(SafetyError):
        validate_write_range(FACTORY_KVS_ADDR, 4096)
    # App A target write is permitted
    validate_write_range(APP_A_ADDR, 32768)


def test_cli_dry_run_end_to_end_pipeline():
    py = sys.executable
    xip_path = ROOT / "firmware/build/suf-xip.bin"
    r_inspect = subprocess.run(
        [py, "-m", "tools.flasher.cli", "inspect", str(xip_path)],
        cwd=ROOT,
        capture_output=True,
        text=True,
    )
    assert r_inspect.returncode == 0, r_inspect.stderr
    data = json.loads(r_inspect.stdout)
    assert data["target_slot"] == "app_a"
    assert data["size_ok"] is True

    # Early DVT serial (92xxxx) MUST be rejected even in dry-run
    r_dvt = subprocess.run(
        [py, "-m", "tools.flasher.cli", "flash", str(xip_path), "--dry-run", "--mock", "--serial", "9200123456"],
        cwd=ROOT,
        capture_output=True,
        text=True,
    )
    assert r_dvt.returncode != 0

    # PVT serial passes dry-run cleanly
    r_flash = subprocess.run(
        [py, "-m", "tools.flasher.cli", "flash", str(xip_path), "--dry-run", "--mock", "--serial", "9901000001"],
        cwd=ROOT,
        capture_output=True,
        text=True,
    )
    assert r_flash.returncode == 0, r_flash.stderr


def test_hygiene_check_zero_proprietary_blobs(tmp_path: Path):
    assert hygiene.scan_repo(ROOT) == []
    rel = tmp_path / "releases" / "v0.5.0-alpha"
    rel.mkdir(parents=True)
    (rel / "suf-xip.bin").write_bytes(b"open-source-suf-build")
    assert hygiene.scan_repo(tmp_path) == []
    (rel / "bruce_pvt_a_prod_signed.bin").write_bytes(b"forbidden")
    assert hygiene.scan_repo(tmp_path) != []


def test_release_manifest_roundtrip_on_compiled_firmware(tmp_path: Path):
    import shutil

    xip_copy = tmp_path / "suf-xip.bin"
    ram_copy = tmp_path / "suf-ram.bin"
    shutil.copy2(ROOT / "firmware/build/suf-xip.bin", xip_copy)
    shutil.copy2(ROOT / "firmware/build/suf-ram.bin", ram_copy)

    m = manifest_mod.generate_manifest(
        artifacts=[
            {"file_path": str(xip_copy), "target_slot": "app_a"},
            {"file_path": str(ram_copy), "target_slot": "dtcm_ram"},
        ],
        version="0.1.0-alpha",
    )
    m_path = tmp_path / "manifest.json"
    manifest_mod.write_manifest(m_path, m)
    res = manifest_mod.verify_manifest(m_path)
    assert res["valid"] is True, res["errors"]
    assert res["checked"] == 2


def test_wifi_companion_hardening_defaults():
    cfg = wifi_guard.WifiCompanionConfig()
    assert wifi_guard.validate_config(cfg) == []
    guard = wifi_guard.WifiSecurityGuard(cfg)
    assert guard.mic_muted is True
    assert guard.is_client_allowed("192.168.2.50") is True
    assert guard.is_client_allowed("8.8.8.8") is False
    assert guard.verify_dtls_fingerprint("a" * 64, "b" * 64) is False
    assert guard.verify_dtls_fingerprint("a" * 64, "a" * 64) is True


def test_policy_rejects_noncanonical_digest_and_plaintext():
    guard = wifi_guard.WifiSecurityGuard(wifi_guard.WifiCompanionConfig())
    for bad in ["a"*32, "z"*64, "é"*64, "0"*65]:
        assert not guard.verify_dtls_fingerprint(bad, bad)
    with pytest.raises(wifi_guard.SecurityPolicyError):
        wifi_guard.validate_config(wifi_guard.WifiCompanionConfig(allow_cleartext_captures=True))


def test_campaign_read_only():
    from tools.diagnostics.campaign import collect
    from tools.flasher.transport import MockTransport
    class Inventory:
        def enumerate(self, *, query_oem):
            assert not query_oem
            return [MockTransport(profile="oem").detected_device()]
    report = collect(Inventory())
    assert not report["installation_allowed"] and not report["identity_verified"]
    assert report["interfaces"][0]["vid_pid"] == "18D1:9400"
    assert "990101234567" not in json.dumps(report)


@pytest.mark.parametrize(("name", "vector"), [("suf-ram.bin", 0), ("suf-xip.bin", 0)])
def test_suf_images_reject_modified_vectors(name, vector):
    image = bytearray((ROOT / "firmware/build" / name).read_bytes())
    # Both RAM and Bootloader-A XIP images place their vector table at offset 0.
    image[vector + 4] ^= 1
    assert inspect_firmware_image(image).errors


def test_inspect_manifest_binds_verified_image_to_target(tmp_path):
    import shutil
    from tools.flasher import cli

    image = tmp_path / "suf-ram.bin"
    shutil.copyfile(ROOT / "firmware/build/suf-ram.bin", image)
    manifest = manifest_mod.generate_manifest([{"file_path": str(image), "target_slot": "dtcm_ram"}])
    path = tmp_path / "manifest.json"
    manifest_mod.write_manifest(path, manifest)
    args = ["inspect", str(image), "--manifest", str(path), "--json"]
    assert cli.main(args) == 0
    manifest["artifacts"][0]["target_slot"] = "app_a"
    manifest_mod.write_manifest(path, manifest)
    assert cli.main(args) == cli.EXIT_SAFETY
    manifest["artifacts"].append(manifest["artifacts"][0])
    manifest_mod.write_manifest(path, manifest)
    assert cli.main(args) == cli.EXIT_SAFETY
