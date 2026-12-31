# SPDX-License-Identifier: MIT
"""NXP i.MX RT106x BootROM SDP (Serial Download Protocol) client over HID."""

from __future__ import annotations

import struct

from .transport import HidLike, TransportError, MockTransport
from .usb_ids import HAB_STATUS_CLOSED, HAB_STATUS_OPEN

SDP_REPORT_CMD = 0x01
SDP_REPORT_DATA = 0x02
SDP_REPORT_HAB = 0x03
SDP_REPORT_DATA_IN = 0x04

SDP_CMD_READ_REGISTER = 0x0101
SDP_CMD_WRITE_FILE = 0x0404
SDP_CMD_ERROR_STATUS = 0x0505
SDP_CMD_JUMP_ADDRESS = 0x0B0B

SDP_WRITE_FILE_COMPLETE = 0x88888888


class SdpError(RuntimeError):
    """Raised when an SDP command fails or returns an unexpected status."""


class SdpClient:
    """Minimal NXP SDP client supporting HAB check, register read, write file, and jump."""

    def __init__(self, transport: HidLike, timeout_ms: int = 2000, *, allow_ram_exec: bool = False) -> None:
        self.transport = transport
        self.timeout_ms = timeout_ms
        self.allow_ram_exec = allow_ram_exec

    def _send_cmd(
        self,
        cmd: int,
        addr: int = 0,
        fmt: int = 0,
        count: int = 0,
        data: int = 0,
    ) -> None:
        if cmd in (SDP_CMD_WRITE_FILE, SDP_CMD_JUMP_ADDRESS) and not isinstance(self.transport, MockTransport):
            if not (self.allow_ram_exec and 0x20000000 <= addr < 0x20020000):
                raise SdpError("Hardware mutations disabled pending validation.")
        pkt = struct.pack(">BHIBIIB", SDP_REPORT_CMD, cmd, addr, fmt, count, data, 0)
        if self.transport.write(pkt) != len(pkt):
            raise TransportError("Incomplete SDP command.")

    def _read_report(self, expected_id: int | None = None, size: int = 1025) -> tuple[int, bytes]:
        raw = self.transport.read(size, self.timeout_ms)
        if not raw:
            raise TransportError("Timed out waiting for SDP response.")
        report_id = raw[0]
        if expected_id is not None and report_id != expected_id:
            raise SdpError(f"Expected SDP report 0x{expected_id:02X}, got 0x{report_id:02X}.")
        return report_id, raw[1:]

    def _read_hab_word(self) -> int:
        _, body = self._read_report(SDP_REPORT_HAB, 64)
        if len(body) < 4:
            raise SdpError("Short SDP HAB status report.")
        return struct.unpack_from("<I", body, 0)[0]

    def error_status(self) -> int:
        """Query SDP ERROR_STATUS (0x0505) to inspect live HAB state non-destructively."""
        self._send_cmd(SDP_CMD_ERROR_STATUS)
        hab = self._read_hab_word()
        _, body = self._read_report(SDP_REPORT_DATA_IN, 64)
        if len(body) < 4:
            raise SdpError("Short SDP ERROR_STATUS payload.")
        return hab

    def hab_status(self) -> str:
        code = self.error_status()
        if code == HAB_STATUS_OPEN:
            return "OPEN"
        if code == HAB_STATUS_CLOSED:
            return "CLOSED"
        return f"UNKNOWN(0x{code:08X})"

    def read_register(self, addr: int, count: int = 4, width_bits: int = 32) -> bytes:
        if count <= 0:
            raise ValueError("count must be positive")
        self._send_cmd(SDP_CMD_READ_REGISTER, addr=addr, fmt=width_bits, count=count)
        self._read_hab_word()
        out = bytearray()
        while len(out) < count:
            _, chunk = self._read_report(SDP_REPORT_DATA_IN, 1025)
            out.extend(chunk)
        return bytes(out[:count])

    def write_file(self, addr: int, data: bytes, chunk_size: int = 1024) -> None:
        if not data:
            raise ValueError("Cannot WRITE_FILE empty payload.")
        if chunk_size <= 0 or chunk_size > 1024:
            raise ValueError("chunk_size must be in 1..1024")
        self._send_cmd(SDP_CMD_WRITE_FILE, addr=addr, count=len(data))
        for offset in range(0, len(data), chunk_size):
            chunk = data[offset : offset + chunk_size]
            self.transport.write(bytes([SDP_REPORT_DATA]) + chunk)
        self._read_hab_word()
        _, status_body = self._read_report(SDP_REPORT_DATA_IN, 64)
        if len(status_body) < 4:
            raise SdpError("Short SDP WRITE_FILE status payload.")
        status = struct.unpack_from("<I", status_body, 0)[0]
        if status != SDP_WRITE_FILE_COMPLETE:
            raise SdpError(f"SDP WRITE_FILE failed with status 0x{status:08X}.")

    def jump_address(self, addr: int) -> None:
        self._send_cmd(SDP_CMD_JUMP_ADDRESS, addr=addr)
        hab = self._read_hab_word()
        if hab not in (HAB_STATUS_OPEN, HAB_STATUS_CLOSED):
            raise SdpError(f"Unexpected HAB response on JUMP_ADDRESS: 0x{hab:08X}.")
