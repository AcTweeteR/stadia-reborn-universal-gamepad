# SPDX-License-Identifier: MIT
"""Unit tests for RateProbe, self-check, HCD extractor, stock patcher, and manifest verifier."""

from __future__ import annotations

import hashlib
import struct
import sys
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
TOOLS_DIR = REPO_ROOT / "tools"
FW_BUILDER_DIR = TOOLS_DIR / "firmware-builder"
for p in (str(TOOLS_DIR), str(FW_BUILDER_DIR)):
    if p not in sys.path:
        sys.path.insert(0, p)

import extract_hcd  # noqa: E402
import manifest as manifest_mod  # noqa: E402
import stock_patcher  # noqa: E402
from diagnostics.rate_probe import compute_rate_stats  # noqa: E402
from diagnostics.selfcheck import run_selfcheck  # noqa: E402
from flasher import cli  # noqa: E402


@pytest.mark.parametrize("hz", [1000.0, 500.0, 250.0])
def test_rate_probe_nominal_frequencies(hz: float) -> None:
    period_ns = round(1_000_000_000 / hz)
    ts = [i * period_ns for i in range(200)]
    stats = compute_rate_stats(ts, expected_hz=hz)
    assert stats.sample_count == 200
    assert stats.interval_count == 199
    assert stats.mean_hz == pytest.approx(hz, rel=1e-3)
    assert stats.median_ms == pytest.approx(1000.0 / hz, rel=1e-3)
    assert stats.jitter_mad_ms == pytest.approx(0.0, abs=1e-6)
    assert stats.dropped_count == 0


def test_rate_probe_jitter_and_drops() -> None:
    # Nominal 1000 Hz (1 ms) with one 3.5 ms drop (> 2 ms) and slight jitter.
    deltas_us = [1000, 1020, 980, 3500, 1010, 990, 2500, 1000]
    ts = [0]
    for d in deltas_us:
        ts.append(ts[-1] + d * 1000)
    stats = compute_rate_stats(ts, expected_hz=1000.0)
    assert stats.dropped_count == 2
    assert stats.min_ms == pytest.approx(0.98)
    assert stats.max_ms == pytest.approx(3.5)
    assert stats.p95_ms >= stats.median_ms
    assert stats.p99_ms >= stats.p95_ms
    assert stats.jitter_mad_ms > 0


def test_selfcheck_mock() -> None:
    res = run_selfcheck("xbox_audio", mock=True)
    assert res.ok is True
    assert res.expected_vid_pid == "045E:02F0"
    assert res.audio_found is True

    res_suf = run_selfcheck("suf", mock=True)
    assert res_suf.ok is True
    assert res_suf.audio_found is None


def test_extract_hcd_synthetic_stream(tmp_path: Path) -> None:
    prefix = b"\xde\xad" * 16
    pkt_w1 = struct.pack("<HBI", 0xFC4C, 70, 0x220000) + b"BRCMcfgS" + bytes(58)
    pkt_w2 = struct.pack("<HB", 0xFC4C, 6) + b"\x04\x01\x02\x03\xee\xff"
    pkt_launch = struct.pack("<HB", 0xFC4E, 4) + b"\x00\x00\x20\x00"
    hcd_seq = pkt_w1 + pkt_w2 + pkt_launch
    blob = prefix + hcd_seq + b"\xff" * 20

    in_file = tmp_path / "synthetic_bruce.bin"
    out_hcd = tmp_path / "bcm43458f.hcd"
    out_hdr = tmp_path / "bcm43458f_hcd.h"
    in_file.write_bytes(blob)

    res = extract_hcd.extract_hcd_to_files(in_file, out_hcd=out_hcd, out_header=out_hdr)
    assert res.offset == len(prefix)
    for bad in (hcd_seq[:-1], hcd_seq * 2, hcd_seq.replace(b"BRCM", b"XXXX"), hcd_seq[73:]):
        with pytest.raises(ValueError):
            extract_hcd.extract_hcd_bytes(bad)
    assert res.size == len(hcd_seq)
    assert res.command_count == 3
    assert res.write_ram_count == 2
    assert out_hcd.read_bytes() == hcd_seq
    hdr_text = out_hdr.read_text(encoding="utf-8")
    assert "bcm43458f_hcd[]" in hdr_text
    assert "0x4C, 0xFC, 0x46" in hdr_text

    # CLI integration check.
    assert cli.main(["extract-hcd", str(in_file), "--out-hcd", str(tmp_path / "cli.hcd")]) == 0


def test_stock_patcher_sha256_gate_and_patches(monkeypatch: pytest.MonkeyPatch, tmp_path: Path) -> None:
    # Mismatched SHA-256 must be refused for both targets.
    with pytest.raises(stock_patcher.PatchError, match="SHA-256 mismatch"):
        stock_patcher.patch_gotham_316382(b"\x00" * 16)
    with pytest.raises(stock_patcher.PatchError, match="SHA-256 mismatch"):
        stock_patcher.patch_bruce_pvt(b"\x00" * 16)

    # Synthetic Gotham 316382 fixture with verified offsets.
    gbuf = bytearray(0x310000)
    for off in stock_patcher.GOTHAM_EP83_BINTERVAL_OFFSETS:
        gbuf[off] = 6
    struct.pack_into("<I", gbuf, stock_patcher.GOTHAM_KVS_HID_POLL_MS, 4)
    gbuf[stock_patcher.GOTHAM_SET_POLL_PERIOD : stock_patcher.GOTHAM_SET_POLL_PERIOD + 2] = b"\x6b\x00"
    struct.pack_into("<I", gbuf, stock_patcher.GOTHAM_KVS_YETI_GAME_POLL_MS, 8)
    struct.pack_into("<I", gbuf, stock_patcher.GOTHAM_KVS_SUPPORT_NO_BAT, 0)
    # Place one inline KVS deadzone entry to exercise dynamic lookup.
    gbuf[0x2000 : 0x2000 + 14] = b"JoyMidDzMilli\x00"
    struct.pack_into("<I", gbuf, 0x2010, 12500)

    g_sha = hashlib.sha256(gbuf).hexdigest()
    monkeypatch.setattr(stock_patcher, "GOTHAM_316382_SHA256", g_sha)

    res = stock_patcher.patch_gotham_316382(bytes(gbuf), support_no_bat=True)
    for off in stock_patcher.GOTHAM_EP83_BINTERVAL_OFFSETS:
        assert res.data[off] == 4
    assert struct.unpack_from("<I", res.data, stock_patcher.GOTHAM_KVS_HID_POLL_MS)[0] == 1
    assert res.data[stock_patcher.GOTHAM_SET_POLL_PERIOD : stock_patcher.GOTHAM_SET_POLL_PERIOD + 2] == b"\x2b\x00"
    assert struct.unpack_from("<I", res.data, stock_patcher.GOTHAM_KVS_YETI_GAME_POLL_MS)[0] == 4
    assert struct.unpack_from("<I", res.data, stock_patcher.GOTHAM_KVS_SUPPORT_NO_BAT)[0] == 1
    assert struct.unpack_from("<I", res.data, 0x2010)[0] == 3500

    # Synthetic Bruce PVT fixture.
    bbuf = bytearray(0xD0000)
    bbuf[stock_patcher.BRUCE_BLE_RUMBLE_FIX_OFFSET] = 0x0A
    bbuf[0x1000 : 0x1000 + 13] = b"SupportNoBat\x00"
    struct.pack_into("<I", bbuf, 0x1010, 0)
    b_sha = hashlib.sha256(bbuf).hexdigest()
    monkeypatch.setattr(stock_patcher, "BRUCE_PVT_SHA256", b_sha)

    in_b = tmp_path / "bruce.bin"
    out_b = tmp_path / "bruce_patched.bin"
    in_b.write_bytes(bbuf)
    assert cli.main(["patch-stock", str(in_b), "--output", str(out_b), "--target", "bruce_pvt"]) == 0
    patched_b = out_b.read_bytes()
    assert patched_b[stock_patcher.BRUCE_BLE_RUMBLE_FIX_OFFSET] == 0x0E
    assert struct.unpack_from("<I", patched_b, 0x1010)[0] == 0
    assert struct.unpack_from("<I", stock_patcher.patch_bruce_pvt(bytes(bbuf), support_no_bat=True).data, 0x1010)[0] == 1


def test_manifest_generate_and_verify(tmp_path: Path) -> None:
    fw = tmp_path / "suf_app_a.bin"
    fw.write_bytes(b"SUF-TEST-PAYLOAD")
    m = manifest_mod.generate_manifest(
        [{"file_path": fw, "target_slot": "app_a"}],
        version="0.2.0",
    )
    mpath = manifest_mod.write_manifest(tmp_path / "manifest.json", m)
    assert manifest_mod.verify_manifest(mpath)["valid"] is True
    assert cli.main(["verify-manifest", str(mpath)]) == 0

    fw.write_bytes(b"CORRUPTED")
    assert manifest_mod.verify_manifest(mpath)["valid"] is False
    assert cli.main(["verify-manifest", str(mpath)]) == 2


def test_manifest_rejects_traversal_and_invalid_schema(tmp_path):
    parent = tmp_path / "out"
    parent.mkdir()
    target = tmp_path / "fw.bin"
    target.write_bytes(b"test")
    data = manifest_mod.generate_manifest([{"file_path": target, "target_slot": "app_a"}])
    data["artifacts"][0]["path"] = "../fw.bin"
    path = manifest_mod.write_manifest(parent / "manifest.json", data)
    assert manifest_mod.verify_manifest(path)["checked"] == 0
    for malformed in ("null", "[]", "{", '{"schema_version":true,"artifacts":[null]}'):
        path.write_text(malformed)
        assert not manifest_mod.verify_manifest(path)["valid"]


def test_audio_requires_device_identity():
    from types import SimpleNamespace
    for name, vid, pid in [("stadia", 0x18D1, 0x9400), ("xbox", 0x045E, 0x02F0)]:
        result = run_selfcheck(name, devices=[SimpleNamespace(vid=vid, pid=pid)])
        assert result.ok and not result.audio_required and result.audio_found is None
    result = run_selfcheck("oem", devices=[SimpleNamespace(vid=0x18D1, pid=0x9400)])
    assert result.usb_found and not result.ok and result.audio_found is None


def test_private_hcd_provider_rejects_mismatches():
    import hashlib
    import private_hcd
    import pytest
    raw = (struct.pack("<HBI", 0xFC4C, 70, 0x220000) + b"BRCMcfgS" + bytes(58)
           + struct.pack("<HBI", 0xFC4E, 4, 0x200000))
    digest = hashlib.sha256(raw).hexdigest()
    assert "hal_bt_get_hcd_weak" in private_hcd.provider(raw, digest)
    for data in (raw[:-1], raw + b"x", b"x" + raw, raw * 2):
        with pytest.raises(ValueError):
            private_hcd.provider(data, hashlib.sha256(data).hexdigest())
    with pytest.raises(ValueError):
        private_hcd.provider(raw, "0" * 64)


def test_release_guard_archive_and_header(tmp_path):
    import json
    import hashlib
    import package_release as release
    import pytest
    with pytest.raises(ValueError, match="header"):
        release.build_release("99.9.9-alpha")
    artifact = tmp_path / "test.bin"
    artifact.write_bytes(b"fixture")
    sources = [(artifact, "test.bin", "", "")]
    folder = tmp_path / "releases" / "v0.5.0-alpha"
    folder.mkdir(parents=True)
    metadata = dict(version="0.5.0-alpha", created_at="2026-12-19T13:00:00Z",
                    installation_allowed=False, hardware_certified=False,
                    artifacts=[dict(path="test.bin", sha256=hashlib.sha256(b"fixture").hexdigest())])
    target = folder / "manifest.json"
    target.write_text(json.dumps(metadata))
    assert release.release_date(tmp_path, "0.5.0-alpha", sources) == metadata["created_at"]
    artifact.write_bytes(b"changed")
    with pytest.raises(ValueError, match="preserved"):
        release.release_date(tmp_path, "0.5.0-alpha", sources)
    assert json.loads(target.read_text()) == metadata
