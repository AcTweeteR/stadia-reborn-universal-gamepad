# SPDX-License-Identifier: MIT
"""Cross-platform HID/USB transports (hidapi native on macOS) and deterministic mock."""

from __future__ import annotations

import struct
from dataclasses import dataclass
from typing import Protocol

from .usb_ids import (
    APP_A_ADDR,
    APP_B_ADDR,
    CTRL_OEM_BATTERY_83,
    CTRL_OEM_BATTERY_84,
    CTRL_OEM_FW_BUILD,
    EXPECTED_DIGPROG_VALUE,
    FIELD_RETURN_MASK,
    FLASH_BASE,
    DTCM_BASE, DTCM_SIZE,
    FLEXSPI_INTR,
    FLEXSPI_IPCR0,
    FLEXSPI_IPCR1,
    FLEXSPI_RFDR0,
    HAB_STATUS_CLOSED,
    HAB_STATUS_OPEN,
    OCOTP_CFG0,
    PID_STADIA_OEM,
    SRC_GPR7,
    USB_ANALOG_DIGPROG,
    VID_GOOGLE,
    lookup_usb_device,
)


class TransportError(RuntimeError):
    """Raised on USB/HID communication failures."""


class HidLike(Protocol):
    def open(self) -> None: ...
    def close(self) -> None: ...
    def write(self, data: bytes) -> int: ...
    def read(self, size: int, timeout_ms: int = 1000) -> bytes: ...


@dataclass
class DetectedDevice:
    vid: int
    pid: int
    mode: str
    product: str
    manufacturer: str = ""
    serial: str = ""
    fw_build: int | None = None
    battery_pct: int | None = None
    backend: str = "hidapi"
    path: str = ""
    hab_status: str | None = None

    @property
    def vid_pid(self) -> str:
        return f"{self.vid:04X}:{self.pid:04X}"


def _import_hid():
    try:
        import hid  # type: ignore
    except ImportError as exc:
        raise TransportError("hidapi is not installed.") from exc
    return hid


def _import_usb():
    try:
        import usb.core  # type: ignore
    except ImportError as exc:
        raise TransportError("pyusb is not installed.") from exc
    return usb.core


class HidTransport:
    """Native hidapi transport (IOHIDManager on macOS — zero root or kext hacks)."""

    def __init__(self, vid: int, pid: int, path: bytes | str | None = None) -> None:
        self.vid = vid
        self.pid = pid
        self.path = path
        self._dev = None

    def open(self) -> None:
        hid = _import_hid()
        dev = hid.device()
        if self.path is not None:
            raw_path = self.path.encode() if isinstance(self.path, str) else self.path
            dev.open_path(raw_path)
        else:
            dev.open(self.vid, self.pid)
        self._dev = dev

    def close(self) -> None:
        if self._dev is not None:
            self._dev.close()
            self._dev = None

    def write(self, data: bytes) -> int:
        if self._dev is None:
            raise TransportError("HID device is not open.")
        return int(self._dev.write(data))

    def read(self, size: int, timeout_ms: int = 1000) -> bytes:
        if self._dev is None:
            raise TransportError("HID device is not open.")
        return bytes(self._dev.read(size, timeout_ms))

    def get_feature_report(self, report_id: int, size: int) -> bytes:
        if self._dev is None:
            raise TransportError("HID device is not open.")
        return bytes(self._dev.get_feature_report(report_id, size))

    def send_feature_report(self, data: bytes) -> int:
        if self._dev is None:
            raise TransportError("HID device is not open.")
        return int(self._dev.send_feature_report(data))

    def __enter__(self) -> HidTransport:
        self.open()
        return self

    def __exit__(self, *_: object) -> None:
        self.close()


class UsbTransport:
    """PyUSB vendor control transport for OEM 18D1:9400 serial/FW/battery queries."""

    def __init__(self, vid: int = VID_GOOGLE, pid: int = PID_STADIA_OEM, *, serial: str | None = None) -> None:
        self.vid = vid
        self.pid = pid
        self.serial = serial
        self._dev = None

    def open(self) -> None:
        usb_core = _import_usb()
        try:
            candidates = usb_core.find(find_all=True, idVendor=self.vid, idProduct=self.pid)
            matches = []
            for candidate in candidates:
                try:
                    if self.serial is None or str(candidate.serial_number or "") == self.serial:
                        matches.append(candidate)
                except (OSError, ValueError):
                    continue
            if len(matches) != 1:
                raise TransportError("PyUSB device identity is missing or ambiguous.")
            dev = matches[0]
        except Exception as exc:
            raise TransportError(f"PyUSB backend error: {exc}") from exc
        self._dev = dev

    def close(self) -> None:
        self._dev = None

    def _vendor_in(self, request: int, length: int = 64, timeout_ms: int = 500) -> bytes:
        if self._dev is None:
            raise TransportError("USB device is not open.")
        return bytes(self._dev.ctrl_transfer(0xC0, request, 0, 0, length, timeout=timeout_ms))

    def read_serial(self) -> str:
        if self._dev is None:
            raise TransportError("USB device is not open.")
        return str(self._dev.serial_number or "")

    def read_fw_build(self) -> int | None:
        raw = self._vendor_in(CTRL_OEM_FW_BUILD, 64)
        if len(raw) >= 4:
            val = struct.unpack_from("<I", raw, 0)[0]
            if val > 0:
                return val
        digits = "".join(ch for ch in raw.decode("ascii", errors="ignore") if ch.isdigit())
        return int(digits) if digits else None

    def read_battery_pct(self) -> int | None:
        for req in (CTRL_OEM_BATTERY_83, CTRL_OEM_BATTERY_84):
            try:
                raw = self._vendor_in(req, 16)
            except Exception:
                continue
            if raw and 0 <= raw[0] <= 100:
                return int(raw[0])
        return None

    def __enter__(self) -> UsbTransport:
        self.open()
        return self

    def __exit__(self, *_: object) -> None:
        self.close()


class DeviceDetector:
    """Cross-platform enumeration of known Stadia / NXP / gamepad USB devices."""

    def enumerate(self, *, query_oem: bool = True) -> list[DetectedDevice]:
        hid = _import_hid()
        found: list[DetectedDevice] = []
        seen_paths: set[str] = set()
        for info in hid.enumerate():
            vid = int(info.get("vendor_id", 0))
            pid = int(info.get("product_id", 0))
            spec = lookup_usb_device(vid, pid)
            if spec is None:
                continue
            raw_path = info.get("path", b"")
            path_str = raw_path.decode("utf-8", errors="replace") if isinstance(raw_path, bytes) else str(raw_path)
            if path_str in seen_paths:
                continue
            seen_paths.add(path_str)
            dev = DetectedDevice(
                vid=vid,
                pid=pid,
                mode=spec.mode,
                product=str(info.get("product_string") or spec.description),
                manufacturer=str(info.get("manufacturer_string") or ""),
                serial=str(info.get("serial_number") or ""),
                backend="hidapi",
                path=path_str,
            )
            if query_oem and (vid, pid) == (VID_GOOGLE, PID_STADIA_OEM):
                self._enrich_oem(dev)
            found.append(dev)
        self._append_pyusb_bootloaders(found)
        return found

    @staticmethod
    def _append_pyusb_bootloaders(found: list[DetectedDevice]) -> None:
        """Detect non-HID Google 2nd-stage Bootloader (18D1:946B) via PyUSB when available."""
        if any(d.vid == VID_GOOGLE and d.pid == 0x946B for d in found):
            return
        try:
            usb_core = _import_usb()
            for dev in usb_core.find(find_all=True, idVendor=VID_GOOGLE, idProduct=0x946B):
                spec = lookup_usb_device(VID_GOOGLE, 0x946B)
                found.append(
                    DetectedDevice(
                        vid=VID_GOOGLE,
                        pid=0x946B,
                        mode=spec.mode if spec else "bootloader",
                        product="Google Stadia Bootloader",
                        manufacturer="Google Inc.",
                        serial="",
                        backend="pyusb",
                        path=f"pyusb:{getattr(dev, 'bus', 0)}:{getattr(dev, 'address', 0)}",
                    )
                )
        except Exception:
            pass

    @staticmethod
    def _enrich_oem(dev: DetectedDevice) -> None:
        # A VID/PID shared by several controllers cannot join two backends.
        if not dev.serial:
            return
        try:
            with UsbTransport(dev.vid, dev.pid, serial=dev.serial) as usb:
                dev.fw_build = usb.read_fw_build()
                dev.battery_pct = usb.read_battery_pct()
        except Exception:
            # Non-fatal: hidapi enumeration still succeeds when libusb backend is unavailable.
            pass


class MockTransport:
    """Deterministic in-memory mock for OEM, SDP (locked/unlocked), and Flashloader."""

    def __init__(
        self,
        profile: str = "sdp_unlocked",
        *,
        serial: str = "990101234567",
        digprog: int = EXPECTED_DIGPROG_VALUE,
        jedec_id: int = 0x17EF,
        flash_size: int = 0x01000000,
        inactive_empty: bool = False,
        fail_read_after: int | None = None,
    ) -> None:
        self.profile = profile
        self.serial = serial
        self.digprog = digprog
        self.jedec_id = jedec_id
        self.opened = False
        self.hab_open = profile == "sdp_unlocked"
        self.field_return = profile in {"sdp_unlocked", "flashloader"}
        self.fail_read_after = fail_read_after
        self._read_calls = 0

        self.registers: dict[int, int] = {
            USB_ANALOG_DIGPROG: digprog,
            OCOTP_CFG0: FIELD_RETURN_MASK if self.field_return else 0,
            SRC_GPR7: 1,
            FLEXSPI_INTR: 1,
            FLEXSPI_IPCR0: 0,
            FLEXSPI_IPCR1: 0,
            FLEXSPI_RFDR0: 0,
        }
        # Sparse flash backing store defaulting to 0xFF (erased NOR).
        self.flash_pages: dict[int, bytearray] = {}
        self.flash_size = flash_size
        self.dtcm = bytearray(DTCM_SIZE)
        self.reset_called = False
        self.jumped_to: int | None = None
        self.erased_regions: list[tuple[int, int]] = []
        self.configured_memories: list[tuple[int, int]] = []
        self.written_blobs: list[tuple[int, bytes]] = []
        self._tx_queue: list[bytes] = []
        self._sdp_expected_write: tuple[int, int] | None = None
        self._sdp_write_buf = bytearray()
        self._bl_data_expected: tuple[str, int, int, int] | None = None
        self._bl_data_buf = bytearray()

        if not inactive_empty:
            self.seed_flash(APP_A_ADDR, b"\x00\x00\x04\x20\x01\x01\x04\x60" + b"\xaa" * 24)
            self.seed_flash(APP_B_ADDR, b"\x00\x00\x04\x20\x01\x01\x84\x60" + b"\xbb" * 24)
        else:
            self.seed_flash(APP_A_ADDR, b"\x00\x00\x04\x20\x01\x01\x04\x60" + b"\xaa" * 24)

    def seed_flash(self, xip_addr: int, data: bytes) -> None:
        base_off = xip_addr - FLASH_BASE
        for i, b in enumerate(data):
            off = base_off + i
            page = off // 4096
            self.flash_pages.setdefault(page, bytearray(b"\xff" * 4096))[off % 4096] = b

    def read_flash_bytes(self, xip_addr: int, length: int) -> bytes:
        base_off = xip_addr - FLASH_BASE
        out = bytearray(length)
        for i in range(length):
            off = base_off + i
            page = self.flash_pages.get(off // 4096)
            out[i] = page[off % 4096] if page is not None else 0xFF
        return bytes(out)

    def detected_device(self) -> DetectedDevice:
        mapping = {
            "oem": (0x18D1, 0x9400, "Stadia Controller rev. A", self.serial, 337784, 82, None),
            "bootloader": (0x18D1, 0x946B, "Google Bootloader", "", None, None, None),
            "sdp_locked": (0x1FC9, 0x0135, "SP Blank RT Family", "", None, None, "CLOSED"),
            "sdp_unlocked": (0x1FC9, 0x0135, "FR Blank RT Family", "", None, None, "OPEN"),
            "flashloader": (0x15A2, 0x0073, "FREESCALE USB COMPOSITE DEVICE", "", None, None, "OPEN"),
        }
        vid, pid, prod, ser, fw, bat, hab = mapping[self.profile]
        spec = lookup_usb_device(vid, pid)
        return DetectedDevice(
            vid=vid,
            pid=pid,
            mode=spec.mode if spec else self.profile,
            product=prod,
            manufacturer="Mock",
            serial=ser,
            fw_build=fw,
            battery_pct=bat,
            backend="mock",
            path=f"mock://{self.profile}",
            hab_status=hab,
        )

    def open(self) -> None:
        self.opened = True

    def close(self) -> None:
        self.opened = False

    def __enter__(self) -> MockTransport:
        self.open()
        return self

    def __exit__(self, *_: object) -> None:
        self.close()

    def write(self, data: bytes) -> int:
        if not self.opened:
            raise TransportError("Mock device is not open.")
        raw = bytes(data)
        if not raw:
            return 0
        report_id = raw[0]
        if self.profile in {"sdp_locked", "sdp_unlocked"}:
            self._handle_sdp_write(report_id, raw[1:])
        else:
            self._handle_blhost_write(report_id, raw[1:])
        return len(raw)

    def read(self, size: int, timeout_ms: int = 1000) -> bytes:
        if not self.opened:
            raise TransportError("Mock device is not open.")
        self._read_calls += 1
        if self.fail_read_after is not None and self._read_calls > self.fail_read_after:
            raise TransportError("Mock simulated USB read failure.")
        if not self._tx_queue:
            return b""
        return self._tx_queue.pop(0)[:size]

    # --- SDP state machine ---
    def _handle_sdp_write(self, report_id: int, body: bytes) -> None:
        if report_id == 0x01 and len(body) >= 16:
            cmd, addr, _fmt, count, _val, _res = struct.unpack_from(">HIBIIB", body, 0)
            hab_word = struct.pack("<I", HAB_STATUS_OPEN if self.hab_open else HAB_STATUS_CLOSED)
            if cmd == 0x0505:  # ERROR_STATUS
                self._tx_queue.append(b"\x03" + hab_word)
                self._tx_queue.append(b"\x04" + hab_word)
            elif cmd == 0x0101:  # READ_REGISTER
                self._tx_queue.append(b"\x03" + hab_word)
                out = bytearray()
                for off in range(0, count, 4):
                    out += struct.pack("<I", self.registers.get(addr + off, 0))
                self._tx_queue.append(b"\x04" + bytes(out[:count]))
            elif cmd == 0x0404:  # WRITE_FILE
                self._sdp_expected_write = (addr, count)
                self._sdp_write_buf = bytearray()
            elif cmd == 0x0B0B:  # JUMP_ADDRESS
                self.jumped_to = addr
                self._tx_queue.append(b"\x03" + hab_word)
            else:
                self._tx_queue.append(b"\x03" + hab_word)
        elif report_id == 0x02 and self._sdp_expected_write is not None:
            addr, expected = self._sdp_expected_write
            need = expected - len(self._sdp_write_buf)
            self._sdp_write_buf.extend(body[:need])
            if len(self._sdp_write_buf) >= expected:
                self.written_blobs.append((addr, bytes(self._sdp_write_buf)))
                self._sdp_expected_write = None
                hab_word = struct.pack("<I", HAB_STATUS_OPEN if self.hab_open else HAB_STATUS_CLOSED)
                self._tx_queue.append(b"\x03" + hab_word)
                self._tx_queue.append(b"\x04" + struct.pack("<I", 0x88888888))

    # --- blhost Flashloader state machine ---
    def _push_bl_resp(self, tag: int, params: list[int], flags: int = 0) -> None:
        payload = struct.pack("<BBBB", tag, flags, 0, len(params))
        for p in params:
            payload += struct.pack("<I", p & 0xFFFFFFFF)
        pkt = struct.pack("<BBH", 0x03, 0x00, len(payload)) + payload
        self._tx_queue.append(pkt)

    def _push_bl_data(self, data: bytes, chunk: int = 56) -> None:
        for i in range(0, len(data), chunk):
            part = data[i : i + chunk]
            self._tx_queue.append(struct.pack("<BBH", 0x04, 0x00, len(part)) + part)

    def _handle_blhost_write(self, report_id: int, body: bytes) -> None:
        if len(body) < 3:
            return
        _pad, plen = struct.unpack_from("<BH", body, 0)
        payload = body[3 : 3 + plen]

        if report_id == 0x02 and self._bl_data_expected is not None:
            op, addr, total, mem_id = self._bl_data_expected
            self._bl_data_buf.extend(payload)
            if len(self._bl_data_buf) >= total:
                blob = bytes(self._bl_data_buf[:total])
                self._bl_data_expected = None
                self.written_blobs.append((addr, blob))
                if op == "write":
                    if FLASH_BASE <= addr < FLASH_BASE + self.flash_size:
                        self.seed_flash(addr, blob)
                    elif DTCM_BASE <= addr and addr + len(blob) <= DTCM_BASE + DTCM_SIZE:
                        self.dtcm[addr - DTCM_BASE:addr - DTCM_BASE + len(blob)] = blob
                    elif len(blob) == 4:
                        val = struct.unpack("<I", blob)[0]
                        self.registers[addr] = val
                        if addr == FLEXSPI_IPCR0:
                            pass
                        elif addr == FLEXSPI_IPCR1:
                            offset = self.registers.get(FLEXSPI_IPCR0, 0)
                            self.registers[FLEXSPI_RFDR0] = struct.unpack(
                                "<I", self.read_flash_bytes(FLASH_BASE + offset, 4)
                            )[0]
                self._push_bl_resp(0xA0, [0, 0x04])
            return

        if report_id != 0x01 or len(payload) < 4:
            return
        tag, _flags, _rsv, nparams = struct.unpack_from("<BBBB", payload, 0)
        params = list(struct.unpack_from(f"<{nparams}I", payload, 4)) if nparams else []

        if tag == 0x07:  # GetProperty
            prop_tag = params[0] if params else 0
            if prop_tag == 1:  # CurrentVersion
                self._push_bl_resp(0xA7, [0, 0x01000400])
            elif prop_tag == 0x0B:  # MaxPacketSize
                self._push_bl_resp(0xA7, [0, 512])
            elif prop_tag == 0x04:  # FlashSizeInBytes
                self._push_bl_resp(0xA7, [0, self.flash_size])
            else:
                self._push_bl_resp(0xA7, [0, 0])
        elif tag == 0x11:  # ConfigureMemory
            mem_id, addr = params[0], params[1]
            self.configured_memories.append((mem_id, addr))
            self._push_bl_resp(0xA0, [0, tag])
        elif tag == 0x02:  # FlashEraseRegion
            addr, length = params[0], params[1]
            self.erased_regions.append((addr, length))
            if FLASH_BASE <= addr < FLASH_BASE + self.flash_size:
                self.seed_flash(addr, b"\xff" * length)
            self._push_bl_resp(0xA0, [0, tag])
        elif tag == 0x04:  # WriteMemory
            addr, length = params[0], params[1]
            mem_id = params[2] if len(params) > 2 else 0
            self._bl_data_expected = ("write", addr, length, mem_id)
            self._bl_data_buf = bytearray()
            self._push_bl_resp(0xA0, [0, tag])
        elif tag == 0x03:  # ReadMemory
            addr, length = params[0], params[1]
            if FLASH_BASE <= addr < FLASH_BASE + self.flash_size:
                data = self.read_flash_bytes(addr, length)
            elif DTCM_BASE <= addr and addr + length <= DTCM_BASE + DTCM_SIZE:
                data = bytes(self.dtcm[addr - DTCM_BASE:addr - DTCM_BASE + length])
            else:
                out = bytearray()
                for off in range(0, length, 4):
                    out += struct.pack("<I", self.registers.get(addr + off, 0))
                data = bytes(out[:length])
            self._push_bl_resp(0xA3, [0, length])
            self._push_bl_data(data)
            self._push_bl_resp(0xA0, [0, tag])
        elif tag == 0x0B:  # Reset
            self.reset_called = True
            self._push_bl_resp(0xA0, [0, tag])
        else:
            self._push_bl_resp(0xA0, [0, tag])
