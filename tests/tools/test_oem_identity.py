# SPDX-License-Identifier: MIT
from types import SimpleNamespace

from tools.flasher import transport


def test_oem_telemetry_matches_serial_and_refuses_ambiguous_units(monkeypatch):
    class UsbDevice:
        def __init__(self, serial, build):
            self.serial_number = serial
            self.build = build

        def ctrl_transfer(self, _type, request, *_args, **_kwargs):
            if request == transport.CTRL_OEM_FW_BUILD:
                return self.build.to_bytes(4, "little")
            return bytes((80,))

    devices = [UsbDevice("second", 222), UsbDevice("first", 111)]
    monkeypatch.setattr(transport, "_import_usb", lambda: SimpleNamespace(find=lambda **_: iter(devices)))
    first = transport.DetectedDevice(0x18d1, 0x9400, "oem", "Stadia", serial="first")
    transport.DeviceDetector._enrich_oem(first)
    assert (first.fw_build, first.battery_pct) == (111, 80)
    devices.append(UsbDevice("first", 333))
    ambiguous = transport.DetectedDevice(0x18d1, 0x9400, "oem", "Stadia", serial="first")
    transport.DeviceDetector._enrich_oem(ambiguous)
    assert ambiguous.fw_build is None and ambiguous.battery_pct is None
    empty = transport.DetectedDevice(0x18d1, 0x9400, "oem", "Stadia")
    transport.DeviceDetector._enrich_oem(empty)
    assert empty.fw_build is None
