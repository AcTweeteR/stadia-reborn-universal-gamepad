# SPDX-License-Identifier: MIT
"""Unit tests for SUF flasher core, safety guards, SDP, flashloader, backup, unlock, and CLI."""

from __future__ import annotations

import hashlib
import json
import struct
import subprocess
import sys
import threading
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
TOOLS_DIR = REPO_ROOT / "tools"
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

from flasher import cli  # noqa: E402
from flasher.backup import BackupCancelledError, run_backup, verify_backup  # noqa: E402
from flasher.flashloader import FlashloaderClient  # noqa: E402
from flasher.safety import (  # noqa: E402
    OperationLog,
    SafetyError,
    check_inactive_slot_nonempty,
    classify_serial,
    inspect_firmware_image,
    validate_hardware,
    validate_write_range,
)
from flasher.sdp import SdpClient  # noqa: E402
from flasher.transport import MockTransport  # noqa: E402
from flasher.unlock import run_unlock  # noqa: E402
from flasher.usb_ids import (  # noqa: E402
    APP_A_ADDR,
    APP_A_SIZE,
    APP_B_ADDR,
    BEE_KVS_START,
    BUILDINFO_FOOTER,
    BUILDINFO_MAGIC,
    DTCM_BASE,
    DTCM_SIZE,
    EXPECTED_DIGPROG_VALUE,
    FACTORY_KVS_ADDR,
    FCB_ADDR,
    HAB_STATUS_CLOSED,
    HAB_STATUS_OPEN,
    IVT_ADDR,
    IVT_HEADER_BYTES,
    SRC_GPR7,
    USB_DEVICES,
)


def _make_app_image(reset_handler: int, *, size: int = 0x800, include_buildinfo: bool = True, build_num: int = 337784) -> bytes:
    buf = bytearray(size)
    struct.pack_into("<2I", buf, 0, 0x20040000, reset_handler)
    if include_buildinfo and size >= 0x500:
        struct.pack_into("<II", buf, 0x400, BUILDINFO_MAGIC, build_num)
        buf[0x408 : 0x408 + 5] = b"bruce"
        struct.pack_into("<I", buf, 0x4FC, BUILDINFO_FOOTER)
    return bytes(buf)


def _make_ivt_image(entry: int, csf: int = 0) -> bytes:
    buf = bytearray(0x400)
    buf[0:4] = IVT_HEADER_BYTES
    struct.pack_into("<7I", buf, 4, entry, 0, 0, 0x20000000, entry & ~0x3FF, csf, 0)
    return bytes(buf)


def test_usb_ids_complete() -> None:
    expected = {
        (0x18D1, 0x9400),
        (0x18D1, 0x946B),
        (0x1FC9, 0x0135),
        (0x15A2, 0x0073),
        (0x045E, 0x02F0),
        (0x045E, 0x028E),
        (0x045E, 0x02B2),
        (0x1209, 0x945F),
        (0x057E, 0x2009),
        (0x054C, 0x09CC),
    }
    assert expected.issubset(USB_DEVICES.keys())


@pytest.mark.parametrize("prefix", ["91", "92", "93", "94"])
def test_classify_serial_blocks_early_dvt(prefix: str) -> None:
    res = classify_serial(f"{prefix}0123456789")
    assert res.revision == "EARLY_DVT"
    assert res.allowed is False
    assert res.hard_blocked is True


@pytest.mark.parametrize("serial", ["9500112233", "9611223344", "9711223344", "9800112233", "9809112233"])
def test_classify_serial_warns_dvt(serial: str) -> None:
    res = classify_serial(serial)
    assert res.revision == "DVT"
    assert res.allowed is True
    assert res.requires_backup is True


def test_classify_serial_pvt_and_unknown() -> None:
    pvt = classify_serial("9901234567")
    assert pvt.revision == "PVT"
    assert pvt.allowed is True
    assert pvt.requires_backup is False

    unk = classify_serial("")
    assert unk.revision == "UNKNOWN"
    assert unk.allowed is False
    assert unk.hard_blocked is False
    assert unk.requires_backup is True


def test_validate_hardware_digprog_jedec_and_serial() -> None:
    ok = validate_hardware(EXPECTED_DIGPROG_VALUE, 0x17C8, "9901234567")
    assert ok.allowed is True
    assert ok.digprog_ok is True
    assert ok.jedec_ok is True
    assert "GD25LQ128" in (ok.flash_name or "")

    bad_soc = validate_hardware(0x00550000, 0x17EF, "9901234567")
    assert bad_soc.allowed is False
    assert bad_soc.digprog_ok is False

    bad_flash = validate_hardware(EXPECTED_DIGPROG_VALUE, 0xDEAD, "9901234567")
    assert bad_flash.allowed is False
    assert bad_flash.jedec_ok is False

    early_dvt = validate_hardware(EXPECTED_DIGPROG_VALUE, 0x17EF, "9201234567")
    assert early_dvt.allowed is False


def test_inspect_firmware_image_ivt_buildinfo_and_limits() -> None:
    app_a = _make_app_image(APP_A_ADDR + 0x101)
    info_a = inspect_firmware_image(app_a)
    assert info_a.target_slot == "app_a"
    assert info_a.size_ok is True
    assert info_a.build_info is not None
    assert info_a.build_info.magic == BUILDINFO_MAGIC
    assert info_a.build_info.footer == BUILDINFO_FOOTER
    assert info_a.build_info.build_number == 337784
    assert info_a.sha256 == hashlib.sha256(app_a).hexdigest()

    app_b = _make_app_image(APP_B_ADDR + 0x201)
    assert inspect_firmware_image(app_b).target_slot == "app_b"

    ivt_signed = _make_ivt_image(DTCM_BASE + 0x400, csf=0x20001000)
    info_ram = inspect_firmware_image(ivt_signed)
    assert info_ram.ivt is not None
    assert info_ram.target_slot == "dtcm_ram"
    assert info_ram.is_signed is True

    oversized_ram = _make_app_image(DTCM_BASE + 0x101, size=DTCM_SIZE + 4, include_buildinfo=False)
    info_over = inspect_firmware_image(oversized_ram)
    assert info_over.target_slot == "dtcm_ram"
    assert info_over.size_ok is False


def test_protected_region_and_inactive_slot_guards() -> None:
    with pytest.raises(SafetyError):
        validate_write_range(FCB_ADDR, 0x1000)
    with pytest.raises(SafetyError):
        validate_write_range(IVT_ADDR, 0x100)
    with pytest.raises(SafetyError):
        validate_write_range(BEE_KVS_START, 0x100)
    with pytest.raises(SafetyError):
        validate_write_range(FACTORY_KVS_ADDR, 0x4000)

    # Explicit override allowed only when requested.
    validate_write_range(FACTORY_KVS_ADDR, 0x100, allow_protected=True)
    # Normal App A/B writes pass.
    validate_write_range(APP_A_ADDR, 0x1000)
    validate_write_range(APP_B_ADDR, 0x1000)

    with pytest.raises(SafetyError):
        check_inactive_slot_nonempty(b"\xff" * 8, "app_b")
    check_inactive_slot_nonempty(b"\x00\x00\x04\x20\x01\x01\x84\x60", "app_b")


def test_operation_log_masks_serial(tmp_path: Path) -> None:
    log_path = tmp_path / "ops.jsonl"
    logger = OperationLog(log_path)
    logger.record("flash", "ok", serial="990198765432", slot="app_a")
    row = json.loads(log_path.read_text(encoding="utf-8").strip())
    assert row["details"]["serial"] == "9901********"


def test_sdp_hab_status_write_and_jump() -> None:
    with MockTransport("sdp_locked") as tx:
        sdp = SdpClient(tx)
        assert sdp.error_status() == HAB_STATUS_CLOSED
        assert sdp.hab_status() == "CLOSED"

    with MockTransport("sdp_unlocked") as tx:
        sdp = SdpClient(tx)
        assert sdp.error_status() == HAB_STATUS_OPEN
        assert sdp.hab_status() == "OPEN"
        sdp.write_file(DTCM_BASE, b"\x01\x02\x03\x04" * 8)
        assert tx.written_blobs[0][0] == DTCM_BASE
        sdp.jump_address(DTCM_BASE + 0x400)
        assert tx.jumped_to == DTCM_BASE + 0x400


def test_unlock_idempotent_and_isolated_subprocess(tmp_path: Path) -> None:
    # Already unlocked must NEVER run external helper or burn fuse again.
    called = []

    def fake_runner(*args, **kwargs):
        called.append((args, kwargs))
        return subprocess.CompletedProcess(args[0], 0, "ok", "")

    with MockTransport("sdp_unlocked") as tx:
        res = run_unlock(SdpClient(tx), permanent=True, confirm_token="REOPEN", runner=fake_runner)
        assert res.already_unlocked is True
        assert res.invoked_external is False
        assert called == []

    # Locked + permanent without REOPEN blocked.
    with MockTransport("sdp_locked") as tx:
        with pytest.raises(SafetyError):
            run_unlock(SdpClient(tx), permanent=True, confirm_token="NOPE", runner=fake_runner)

    # Locked + dry-run does not execute subprocess.
    with MockTransport("sdp_locked") as tx:
        res = run_unlock(SdpClient(tx), permanent=False, dry_run=True, runner=fake_runner)
        assert res.dry_run is True
        assert res.invoked_external is False
        assert called == []

    # Locked + external script runs in isolated subprocess.
    fake_script = tmp_path / "nxp_sdp_overrun_stub.py"
    fake_script.write_text("# stub\n", encoding="utf-8")
    with MockTransport("sdp_locked") as tx:
        res = run_unlock(
            SdpClient(tx),
            permanent=True,
            confirm_token="REOPEN",
            overrun_script=fake_script,
            runner=fake_runner,
        )
        assert res.invoked_external is True
        assert "--permanent" in res.command
        assert called[0][1]["input"] == "REOPEN\n"


def test_backup_success_cancel_and_verify(tmp_path: Path) -> None:
    with MockTransport("flashloader") as tx:
        client = FlashloaderClient(tx)
        assert client.read_field_return_fuse() is True
        bin_path, man_path = run_backup(
            client,
            0x040000,
            32,
            tmp_path,
            region_name="custom",
            chunk_size=16,
            serial="990112345678",
        )
        assert bin_path.exists() and man_path.exists()
        result = verify_backup(bin_path, man_path)
        assert result["valid"] and result["simulation"] is True
        original = json.loads(man_path.read_text())
        for field, value in [("schema_version", True), ("simulation", False), ("start_offset", "0xFFFFFF"),
                             ("file", "other.bin"), ("region", "full"), ("length", 0)]:
            man_path.write_text(json.dumps({**original, field: value}))
            assert not verify_backup(bin_path, man_path)["valid"]
        man_path.write_text(json.dumps(original))
        # Tamper detection.
        bin_path.write_bytes(b"\x00" * 32)
        assert verify_backup(bin_path, man_path)["valid"] is False

    # Cancellation deletes partial .bin file.
    cancel_dir = tmp_path / "cancel"
    ev = threading.Event()

    def cancel_after_first(done: int, total: int) -> None:
        ev.set()

    with MockTransport("flashloader") as tx:
        client = FlashloaderClient(tx)
        with pytest.raises(BackupCancelledError):
            run_backup(
                client,
                0x040000,
                32,
                cancel_dir,
                region_name="custom",
                chunk_size=16,
                cancel_event=ev,
                progress_cb=cancel_after_first,
            )
    assert list(cancel_dir.glob("*.bin")) == []
    assert list(cancel_dir.glob("*.manifest.json")) == []


def test_switch_to_slot_b() -> None:
    with MockTransport("flashloader") as tx:
        client = FlashloaderClient(tx)
        client.switch_to_slot_b()
        assert tx.registers[SRC_GPR7] == 2
        assert tx.reset_called is True


def test_cli_exit_codes_and_dry_run(tmp_path: Path) -> None:
    app_img = tmp_path / "app_a.bin"
    app_img.write_bytes(_make_app_image(APP_A_ADDR + 0x101))
    log_path = tmp_path / "audit.jsonl"

    assert cli.main(["detect", "--mock", "--json"]) == 0
    assert cli.main(["diagnose", "--mock", "--json"]) == 0
    assert cli.main(["inspect", str(app_img), "--json"]) == 0
    assert cli.main(["unlock", "--mock", "--dry-run"]) == 0
    assert cli.main(["unlock", "--mock", "--mock-unlocked"]) == 0
    assert cli.main(["recover-slot-b", "--mock"]) == 0
    assert cli.main(["rate-probe", "--mock", "--json"]) == 0

    # Dry-run flash on valid PVT unit passes.
    assert cli.main(["flash", str(app_img), "--mock", "--serial", "9901234567", "--dry-run", "--log", str(log_path)]) == 0
    assert log_path.exists()

    # Early DVT serial blocked with exit code 2.
    assert cli.main(["flash", str(app_img), "--mock", "--serial", "9201234567", "--dry-run"]) == 2

    # Inactive slot empty blocked with exit code 2.
    assert cli.main(["flash", str(app_img), "--mock", "--serial", "9901234567", "--mock-inactive-empty", "--dry-run"]) == 2


@pytest.mark.parametrize("args", [["backup"], ["flash", "missing.bin"], ["recover-slot-b"], ["unlock"]])
def test_preflight_blocks_hardware_before_open(args):
    assert cli.main(args) == 2


def test_transfer_failure_removes_partial(tmp_path):
    class ShortRead:
        def flash_read_fast32(self, offset, length, **kwargs):
            return bytes(length) if offset == 0 else b""
    with pytest.raises(IOError):
        run_backup(ShortRead(), 0, 8, tmp_path, chunk_size=4)
    assert not list(tmp_path.iterdir())
    with pytest.raises(ValueError):
        run_backup(ShortRead(), 0xFFFFFC, 8, tmp_path)


def test_malformed_hid_lengths():
    from flasher.flashloader import FlashloaderError
    from flasher.transport import TransportError
    from unittest.mock import Mock
    tx = Mock()
    client = FlashloaderClient(tx)
    for length in range(64):
        tx.read.return_value = bytes([3, 0, length, 0]) + bytes(max(0, length - 1))
        with pytest.raises(FlashloaderError):
            client._read_packet()
    tx.read.return_value = b""
    with pytest.raises(TransportError):
        client._read_packet()


@pytest.mark.parametrize("command", ["detect", "diagnose", "rate-probe"])
def test_json_labels_simulation(command, capsys):
    assert cli.main([command, "--mock", "--json"]) == 0
    assert json.loads(capsys.readouterr().out)["simulation"] is True


def test_partial_is_not_named_region(tmp_path):
    with pytest.raises(ValueError):
        run_backup(None, 0x040000, 32, tmp_path, region_name="app_a")


def test_mock_ram_readback():
    with MockTransport("flashloader") as tx:
        client = FlashloaderClient(tx)
        data = bytes(range(251)) * 18
        client.write_memory(0x20000000, data, guard_nor=False)
        client.verify_memory(0x20000000, data)
        tx.dtcm[len(data)-1] ^= 1
        with pytest.raises(SafetyError):
            client.verify_memory(0x20000000, data)


def test_compare_backups_offline_only(tmp_path, monkeypatch, capsys):
    from flasher import backup
    monkeypatch.setattr(backup, "FLASH_SIZE", 4096)
    monkeypatch.setitem(backup.REGIONS, "full", (0, 4096))
    data = bytes(range(256)) * 16

    def save(n, payload=data, serial="AB12********", stamp=None, sim=False, region="full"):
        path = tmp_path / (("simulation" if sim else "suf") + f"_backup_{region}_{n}.bin")
        path.write_bytes(payload)
        path.with_suffix(".manifest.json").write_text(json.dumps({
            "schema_version": 1, "simulation": sim, "region": region, "length": len(payload),
            "start_offset": "0x000000", "sha256": hashlib.sha256(payload).hexdigest(),
            "file": path.name, "created_at": stamp or f"2025-01-01T10:00:{n:02d}+00:00",
            "serial_masked": serial,
        }))
        return path

    a, b = save(1), save(2)
    assert cli.main(["compare-backups", str(a), str(b)]) == 0
    output = capsys.readouterr().out
    assert "AB12" not in output and str(a) not in output
    assert json.loads(output) == {"matching": True, "device_identity_verified": False,
                                  "installation_allowed": False, "errors": []}
    for other in (a, save(3, data[::-1]), save(4, sim=True), save(5, region="custom"),
                  save(6, data[:-4]), save(7, serial="ZZ12********"), save(8, serial=""),
                  save(9, stamp="2025-01-01T10:00:01+00:00"), save(10, stamp="invalid")):
        assert not backup.compare_backups(a, other)["matching"]
    b.unlink()
    b.hardlink_to(a)
    assert not backup.compare_backups(a, b)["matching"]
    b.unlink()
    b.symlink_to(a)
    assert not backup.compare_backups(a, b)["matching"]
    assert not backup.compare_backups(save(11, bytes(4096)), save(12, bytes(4096)))["matching"]
    assert cli.main(["compare-backups", str(a), str(b)]) == cli.EXIT_SAFETY
