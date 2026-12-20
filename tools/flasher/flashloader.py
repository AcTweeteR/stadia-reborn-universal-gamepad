# SPDX-License-Identifier: MIT
"""NXP blhost flashloader client (15A2:0073) with region safety and FlexSPI fast32 reads."""

from __future__ import annotations

import struct
import threading
from typing import Callable

from .safety import SafetyError, validate_write_range
from .transport import HidLike, TransportError, MockTransport
from .usb_ids import (
    FIELD_RETURN_MASK,
    FLEXSPI_INTR,
    FLEXSPI_IPCMD,
    FLEXSPI_IPCR0,
    FLEXSPI_IPCR1,
    FLEXSPI_IPRXFCR,
    FLEXSPI_RFDR0,
    OCOTP_CFG0,
    SRC_GPR7,
    USB_ANALOG_DIGPROG,
)

BL_REPORT_CMD = 0x01
BL_REPORT_DATA_OUT = 0x02
BL_REPORT_RESP = 0x03
BL_REPORT_DATA_IN = 0x04

TAG_FLASH_ERASE_REGION = 0x02
TAG_READ_MEMORY = 0x03
TAG_WRITE_MEMORY = 0x04
TAG_GET_PROPERTY = 0x07
TAG_RESET = 0x0B
TAG_CONFIGURE_MEMORY = 0x11

TAG_GENERIC_RESPONSE = 0xA0
TAG_READ_MEMORY_RESPONSE = 0xA3
TAG_GET_PROPERTY_RESPONSE = 0xA7


class FlashloaderError(RuntimeError):
    """Raised when a blhost command returns a non-zero status or invalid packet."""


class FlashloaderClient:
    """Minimal blhost HID framing client for NXP Flashloader (15A2:0073)."""

    def __init__(self, transport: HidLike, timeout_ms: int = 5000) -> None:
        self.transport = transport
        self.timeout_ms = timeout_ms

    def _send_cmd(self, tag: int, params: list[int], flags: int = 0) -> None:
        if not isinstance(self.transport, MockTransport) and tag not in {TAG_READ_MEMORY, TAG_GET_PROPERTY}:
            raise FlashloaderError("Hardware mutations disabled pending validation.")
        payload = struct.pack("<BBBB", tag, flags, 0, len(params))
        for p in params:
            payload += struct.pack("<I", p & 0xFFFFFFFF)
        pkt = struct.pack("<BBH", BL_REPORT_CMD, 0x00, len(payload)) + payload
        if self.transport.write(pkt) != len(pkt):
            raise TransportError("Incomplete HID write.")

    def _send_data(self, chunk: bytes) -> None:
        pkt = struct.pack("<BBH", BL_REPORT_DATA_OUT, 0x00, len(chunk)) + chunk
        if self.transport.write(pkt) != len(pkt):
            raise TransportError("Incomplete HID write.")

    def _read_packet(self, size: int = 1025) -> tuple[int, bytes]:
        raw = self.transport.read(size, self.timeout_ms)
        if not raw:
            raise TransportError("Timed out waiting for Flashloader response.")
        report_id = raw[0]
        if len(raw) < 4:
            raise FlashloaderError("Truncated blhost HID packet.")
        _pad, plen = struct.unpack_from("<BH", raw, 1)
        if not plen or plen > len(raw) - 4:
            raise FlashloaderError("Invalid blhost frame length.")
        return report_id, raw[4 : 4 + plen]

    def _read_response(self, expected_tag: int | None = None) -> tuple[int, list[int]]:
        report_id, payload = self._read_packet()
        if report_id != BL_REPORT_RESP:
            raise FlashloaderError(f"Expected blhost resp 0x03, got 0x{report_id:02X}.")
        if len(payload) < 4:
            raise FlashloaderError("Truncated blhost response header.")
        tag, _flags, _rsv, nparams = struct.unpack_from("<BBBB", payload, 0)
        if expected_tag is not None and tag != expected_tag:
            raise FlashloaderError(f"Expected blhost tag 0x{expected_tag:02X}, got 0x{tag:02X}.")
        if len(payload) != 4 + 4 * nparams:
            raise FlashloaderError("Invalid blhost response parameter count.")
        params = list(struct.unpack_from(f"<{nparams}I", payload, 4)) if nparams else []
        return tag, params

    def _expect_ok(self, cmd_name: str) -> None:
        _, params = self._read_response(TAG_GENERIC_RESPONSE)
        status = params[0] if params else -1
        if status != 0:
            raise FlashloaderError(f"{cmd_name} failed with blhost status 0x{status & 0xFFFFFFFF:08X}.")

    def get_property(self, prop_tag: int, memory_id: int = 0) -> list[int]:
        self._send_cmd(TAG_GET_PROPERTY, [prop_tag, memory_id])
        _, params = self._read_response(TAG_GET_PROPERTY_RESPONSE)
        if not params or params[0] != 0:
            status = params[0] if params else -1
            raise FlashloaderError(f"GetProperty(0x{prop_tag:02X}) failed: 0x{status & 0xFFFFFFFF:08X}.")
        return params[1:]

    def configure_memory(self, memory_id: int, config_addr: int) -> None:
        self._send_cmd(TAG_CONFIGURE_MEMORY, [memory_id, config_addr])
        self._expect_ok("ConfigureMemory")

    def flash_erase_region(
        self,
        addr: int,
        length: int,
        memory_id: int = 0,
        *,
        allow_protected: bool = False,
    ) -> None:
        validate_write_range(addr, length, allow_protected=allow_protected)
        self._send_cmd(TAG_FLASH_ERASE_REGION, [addr, length, memory_id])
        self._expect_ok("FlashEraseRegion")

    def write_memory(
        self,
        addr: int,
        data: bytes,
        memory_id: int = 0,
        *,
        chunk_size: int = 512,
        allow_protected: bool = False,
        guard_nor: bool = True,
    ) -> None:
        if not data:
            raise ValueError("Cannot WriteMemory empty data.")
        if guard_nor and (0x60000000 <= addr <= 0x60FFFFFF):
            validate_write_range(addr, len(data), allow_protected=allow_protected)
        self._send_cmd(TAG_WRITE_MEMORY, [addr, len(data), memory_id], flags=1)
        self._expect_ok("WriteMemory")
        for off in range(0, len(data), chunk_size):
            self._send_data(data[off : off + chunk_size])
        self._expect_ok("WriteMemory(data)")

    def verify_memory(self, addr: int, expected: bytes) -> None:
        for offset in range(0, len(expected), 4096):
            chunk = expected[offset:offset + 4096]
            if self.read_memory(addr + offset, len(chunk)) != chunk:
                raise SafetyError(f"Readback mismatch at 0x{addr + offset:08X}.")

    def read_memory(self, addr: int, length: int, memory_id: int = 0) -> bytes:
        if length <= 0:
            raise ValueError("length must be positive.")
        self._send_cmd(TAG_READ_MEMORY, [addr, length, memory_id])
        _, params = self._read_response(TAG_READ_MEMORY_RESPONSE)
        if not params or params[0] != 0:
            status = params[0] if params else -1
            raise FlashloaderError(f"ReadMemory failed: 0x{status & 0xFFFFFFFF:08X}.")
        if len(params) != 2 or params[1] != length:
            raise FlashloaderError("Unexpected read length.")
        out = bytearray()
        while len(out) < length:
            report_id, payload = self._read_packet()
            if report_id != BL_REPORT_DATA_IN:
                raise FlashloaderError(f"Expected blhost data-in 0x04, got 0x{report_id:02X}.")
            if len(out) + len(payload) > length:
                raise FlashloaderError("Too much data returned.")
            out.extend(payload)
        self._expect_ok("ReadMemory(done)")
        return bytes(out[:length])

    def reset(self) -> None:
        self._send_cmd(TAG_RESET, [])
        self._expect_ok("Reset")

    def read_u32(self, addr: int) -> int:
        return struct.unpack("<I", self.read_memory(addr, 4))[0]

    def write_u32(self, addr: int, value: int) -> None:
        # Internal register write (never inside XIP NOR range).
        self.write_memory(addr, struct.pack("<I", value & 0xFFFFFFFF), guard_nor=False)

    def read_field_return_fuse(self) -> bool:
        """Read OCOTP_CFG0 (0x401F4400) bit 31 (FIELD_RETURN)."""
        return bool(self.read_u32(OCOTP_CFG0) & FIELD_RETURN_MASK)

    def read_digprog(self) -> int:
        """Read USB_ANALOG_DIGPROG (0x400D8260)."""
        return self.read_u32(USB_ANALOG_DIGPROG)

    def flash_read_fast32(
        self,
        flash_offset: int,
        length: int,
        *,
        progress_cb: Callable[[int, int], None] | None = None,
        cancel_event: threading.Event | None = None,
        seq_id: int = 0,
    ) -> bytes:
        """Read NOR flash 4 bytes at a time via FlexSPI IP commands (8 USB tx/word).

        Required on restricted_ivt_flashloader.bin where RFDR FIFO batch reads fail (0x27d8).
        """
        if flash_offset < 0 or length < 0:
            raise ValueError("flash_offset and length must be non-negative.")
        if flash_offset % 4 != 0 or length % 4 != 0:
            raise ValueError("flash_offset and length must be 4-byte aligned.")

        out = bytearray()
        ipcr1_val = (4 & 0xFFFF) | ((seq_id & 0xF) << 16) | (1 << 24)
        for rel in range(0, length, 4):
            if cancel_event is not None and cancel_event.is_set():
                raise InterruptedError("FlexSPI read cancelled by caller.")
            # 8 compact register ops per word (4 writes + 1 read + cleanup folded cleanly).
            self.write_u32(FLEXSPI_IPRXFCR, 1)
            self.write_u32(FLEXSPI_INTR, 1)
            self.write_u32(FLEXSPI_IPCR0, flash_offset + rel)
            self.write_u32(FLEXSPI_IPCR1, ipcr1_val)
            self.write_u32(FLEXSPI_IPCMD, 1)
            if self.read_u32(FLEXSPI_INTR) != 1:
                raise FlashloaderError("FlexSPI completion not confirmed.")
            word = self.read_u32(FLEXSPI_RFDR0)
            self.write_u32(FLEXSPI_INTR, 1)
            out += struct.pack("<I", word)
            if progress_cb is not None:
                progress_cb(rel + 4, length)
        return bytes(out)

    def switch_to_slot_b(self) -> None:
        """Select Application Slot B via SRC_GPR7 (0x400F8038) = 2 and reboot."""
        self.write_u32(SRC_GPR7, 2)
        self.reset()
