# SPDX-License-Identifier: MIT
"""Verified USB VID:PIDs, NOR 16 MiB layout, registers, and JEDEC IDs for H2B (RT1061)."""

from __future__ import annotations

from dataclasses import dataclass


@dataclass(frozen=True)
class UsbDeviceSpec:
    vid: int
    pid: int
    mode: str
    description: str


# Verified USB VID:PID matrix
VID_GOOGLE = 0x18D1
PID_STADIA_OEM = 0x9400
PID_GOOGLE_BOOTLOADER = 0x946B

VID_NXP_SDP = 0x1FC9
PID_NXP_SDP = 0x0135

VID_NXP_FLASHLOADER = 0x15A2
PID_NXP_FLASHLOADER = 0x0073

VID_MICROSOFT = 0x045E
PID_XBOX_AUDIO_CFW = 0x02F0
PID_XBOX_360 = 0x028E
PID_XBOX_V23_CFW = 0x02B2

VID_PIDCODES = 0x1209
PID_SUF_CUSTOM = 0x945F

VID_NINTENDO = 0x057E
PID_SWITCH_PRO = 0x2009

VID_SONY = 0x054C
PID_DS4 = 0x09CC

USB_DEVICES: dict[tuple[int, int], UsbDeviceSpec] = {
    (0x18D1, 0x9400): UsbDeviceSpec(0x18D1, 0x9400, "oem", "Stadia Controller OEM / Stock / 1000Hz"),
    (0x18D1, 0x946B): UsbDeviceSpec(0x18D1, 0x946B, "bootloader", "Google 2nd-Stage Bootloader"),
    (0x1FC9, 0x0135): UsbDeviceSpec(0x1FC9, 0x0135, "sdp", "NXP i.MX RT106x BootROM SDP"),
    (0x15A2, 0x0073): UsbDeviceSpec(0x15A2, 0x0073, "flashloader", "NXP Flashloader (RAM)"),
    (0x045E, 0x02F0): UsbDeviceSpec(0x045E, 0x02F0, "xbox_audio", "Custom Xbox Wireless Controller + UAC"),
    (0x045E, 0x028E): UsbDeviceSpec(0x045E, 0x028E, "xusb", "Xbox 360 / XUSB Controller"),
    (0x045E, 0x02B2): UsbDeviceSpec(0x045E, 0x02B2, "xbox_v23", "Custom Xbox Controller (v2.3)"),
    (0x1209, 0x945F): UsbDeviceSpec(0x1209, 0x945F, "suf", "SUF Universal HID Controller"),
    (0x057E, 0x2009): UsbDeviceSpec(0x057E, 0x2009, "switch_pro", "Nintendo Switch Pro Controller"),
    (0x054C, 0x09CC): UsbDeviceSpec(0x054C, 0x09CC, "ds4", "Sony DualShock 4 Controller"),
}

# OEM USB vendor control requests (18D1:9400)
CTRL_OEM_FW_BUILD = 0x81
CTRL_OEM_BATTERY_83 = 0x83
CTRL_OEM_BATTERY_84 = 0x84

# 16 MiB QSPI NOR Flash XIP map (FlexSPI @ 0x402A8000)
FLASH_BASE = 0x60000000
FLASH_SIZE = 0x01000000  # 16 MiB
FLASH_END = FLASH_BASE + FLASH_SIZE - 1

FCB_ADDR = 0x60000000
FCB_SIZE = 0x1000

IVT_ADDR = 0x60001000
IVT_SIZE = 0x1000

BEE_KVS_START = 0x60006000
BEE_KVS_END = 0x6003FFFF

FACTORY_KVS_ADDR = 0x60038000
FACTORY_KVS_SIZE = 0x4000

BOOTLOADER_KVS_ADDR = 0x6003C000
BOOTLOADER_KVS_SIZE = 0x4000

APP_A_ADDR = 0x60040000
APP_A_SIZE = 0x7C0000  # 7.75 MiB

BL_A_ADDR = 0x60800000
BL_A_SIZE = 0x20000  # 128 KiB

BL_B_ADDR = 0x60820000
BL_B_SIZE = 0x20000  # 128 KiB

APP_B_ADDR = 0x60840000
APP_B_SIZE = 0x7C0000  # 7.75 MiB

# Default BootROM DTCM layout
DTCM_BASE = 0x20000000
DTCM_SIZE = 0x20000  # 128 KiB

# Protected NOR ranges (blocked by default against accidental overwrite)
PROTECTED_RANGES: tuple[tuple[str, int, int], ...] = (
    ("FCB/Boot IVT", FCB_ADDR, IVT_ADDR + IVT_SIZE - 1),
    ("BEE/Factory KVS", BEE_KVS_START, BEE_KVS_END),
)

# Named NOR partition descriptors (name, xip_start, size)
PARTITIONS: dict[str, tuple[int, int]] = {
    "fcb": (FCB_ADDR, FCB_SIZE),
    "ivt": (IVT_ADDR, IVT_SIZE),
    "bee_kvs": (BEE_KVS_START, BEE_KVS_END - BEE_KVS_START + 1),
    "factory_kvs": (FACTORY_KVS_ADDR, FACTORY_KVS_SIZE),
    "bootloader_kvs": (BOOTLOADER_KVS_ADDR, BOOTLOADER_KVS_SIZE),
    "app_a": (APP_A_ADDR, APP_A_SIZE),
    "bl_a": (BL_A_ADDR, BL_A_SIZE),
    "bl_b": (BL_B_ADDR, BL_B_SIZE),
    "app_b": (APP_B_ADDR, APP_B_SIZE),
}

# Verified RT1061 registers
SRC_GPR7 = 0x400F8038  # Boot slot selector (1 = App A, 2 = App B)
OCOTP_CFG0 = 0x401F4400  # Bit 31 = FIELD_RETURN
FIELD_RETURN_MASK = 0x80000000
USB_ANALOG_DIGPROG = 0x400D8260  # Expected 0x006C0000 (106XA0)
EXPECTED_DIGPROG_FAMILY = 0x006C  # upper 16 bits
EXPECTED_DIGPROG_VALUE = 0x006C0000

FLEXSPI_BASE = 0x402A8000
FLEXSPI_INTR = FLEXSPI_BASE + 0x14
FLEXSPI_IPRXFCR = FLEXSPI_BASE + 0x18
FLEXSPI_IPCR0 = FLEXSPI_BASE + 0xA0
FLEXSPI_IPCR1 = FLEXSPI_BASE + 0xA4
FLEXSPI_IPCMD = FLEXSPI_BASE + 0xB0
FLEXSPI_RFDR0 = FLEXSPI_BASE + 0x100

# Verified JEDEC flash IDs (manufacturer + density bytes as u16)
JEDEC_FLASH_IDS: dict[int, tuple[str, str, str]] = {
    0x17C8: ("GigaDevice", "GD25LQ128", "Giga-16m"),
    0x17EF: ("Winbond", "W25Q128JW", "Winbond-16m"),
}

# HABv4 status codes returned by SDP ERROR_STATUS (0x0505)
HAB_STATUS_OPEN = 0x56787856
HAB_STATUS_CLOSED = 0x12343412

# Firmware header markers
IVT_HEADER_BE = 0xD1002041  # bytes on flash: D1 00 20 41
IVT_HEADER_BYTES = b"\xd1\x00\x20\x41"
BUILDINFO_MAGIC = 0x747315A2
BUILDINFO_FOOTER = 0x4786CD88
BUILDINFO_SIZE = 0x100
BUILDINFO_DEFAULT_OFFSET = 0x400

# Firmware build threshold (Gotham Wi-Fi vs Bruce BT)
BRUCE_MIN_BUILD = 320480


def lookup_usb_device(vid: int, pid: int) -> UsbDeviceSpec | None:
    return USB_DEVICES.get((vid, pid))


def format_vid_pid(vid: int, pid: int) -> str:
    return f"{vid:04X}:{pid:04X}"
