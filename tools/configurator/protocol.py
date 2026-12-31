# SPDX-License-Identifier: MIT
"""Binary packet codec & client for SUF Vendor HID reports 0xF0..0xF8 (MIT).

Matches firmware/profiles/profile_suf_vendor.c and firmware/core/suf_types.h byte-for-byte.
"""

from __future__ import annotations

import json
import dataclasses
import struct
from dataclasses import asdict, dataclass, field
from enum import IntEnum
from typing import Any, Protocol

VENDOR_PACKET_SIZE = 64
VENDOR_RESET_MAGIC = 0x5253  # "RS"

VENDOR_OK = 0x00
VENDOR_ERR_ARG = 0x01
VENDOR_ERR_CMD = 0x02

VENDOR_OP_GET = 0x00
VENDOR_OP_SET = 0x01

SCHEMA_ID = "suf-profile/v1"


class ReportId(IntEnum):
    INFO_TELEMETRY = 0xF0
    PROFILE_RATE = 0xF1
    STICK_CONFIG = 0xF2
    REMAP = 0xF3
    HW_OPTIONS = 0xF4
    SELF_TEST = 0xF5
    PERSIST = 0xF6
    REBOOT = 0xF7
    BT_AUDIO_DIAG = 0xF8


BT_SLOT_COUNT = 4
BT_STATE_NAMES: tuple[str, ...] = (
    "DISABLED",
    "NO_HCD",
    "BOOTING",
    "CONFIGURING",
    "READY",
    "CONNECTING",
    "CONNECTED",
    "SUSPENDED",
    "FAULT",
)
BT_MODE_NAMES: tuple[str, ...] = ("CLASSIC", "BLE")
AUDIO_RT_STATE_NAMES: tuple[str, ...] = (
    "DISABLED_UNVERIFIED",
    "IDLE_NO_JACK",
    "PLAYBACK_READY",
    "HEADSET_4POLE_MUTED",
    "CAPTURE_AUTHORIZED",
    "FAULT",
)
PERSISTENCE_MODE_NAMES: tuple[str, ...] = ("volatile_ram", "nor_verified")


PROFILE_NAMES: tuple[str, ...] = (
    "XINPUT",
    "UNIVERSAL_HID",
    "STADIA",
    "SWITCH_PRO",
    "DS4",
)
POLL_RATES: tuple[int, ...] = (125, 250, 500, 1000)
DZ_MODE_NAMES: tuple[str, ...] = ("NONE", "CIRCULAR", "RADIAL", "SQUARE_IKUN")
CURVE_NAMES: tuple[str, ...] = ("LINEAR", "EXPO", "S_CURVE", "AGGRESSIVE")
HAPTICS_PROFILE_NAMES: tuple[str, ...] = ("LINEAR", "SOFT", "STRONG")
LED_MODE_NAMES: tuple[str, ...] = ("SOLID", "REACTIVE", "NIGHT", "OFF")
JACK_STATE_NAMES: tuple[str, ...] = ("NONE", "HEADPHONES_3POLE", "HEADSET_4POLE")
SPECIAL_ACTION_NAMES: tuple[str, ...] = (
    "NONE",
    "MIC_MUTE",
    "LED_CYCLE",
    "PROFILE_CYCLE",
    "VOL_UP",
    "VOL_DOWN",
    "PRECISION",
)
BUTTON_NAMES: tuple[str, ...] = (
    "A",
    "B",
    "X",
    "Y",
    "L1",
    "R1",
    "L3",
    "R3",
    "DPAD_UP",
    "DPAD_DOWN",
    "DPAD_LEFT",
    "DPAD_RIGHT",
    "MENU",
    "OPTIONS",
    "STADIA",
    "ASSISTANT",
    "CAPTURE",
)
REBOOT_MODES: dict[str, int] = {
    "NORMAL": 1,
    "SLOT_B_WIFI": 2,
    "SDP_RECOVERY": 3,
}
BTN_COUNT = 17
BTN_IDX_NONE = 0xFF


class ProtocolError(ValueError):
    """Raised on malformed packets, invalid config fields, or device error status."""


class PacketTransport(Protocol):
    def write(self, data: bytes) -> int: ...
    def read(self, size: int, timeout_ms: int = 1000) -> bytes: ...


def _is_strict_int(value: Any) -> bool:
    return isinstance(value, int) and not isinstance(value, bool)


def _check_int(name: str, value: Any, lo: int, hi: int) -> int:
    if not _is_strict_int(value) or not (lo <= value <= hi):
        raise ProtocolError(f"{name} must be an integer in [{lo}, {hi}], got {value!r}.")
    return int(value)


def _check_enum(name: str, value: Any, options: tuple[str, ...]) -> str:
    if not isinstance(value, str) or value not in options:
        raise ProtocolError(f"{name} must be one of {options}, got {value!r}.")
    return value


def _check_bool(name: str, value: Any) -> bool:
    if not isinstance(value, bool):
        raise ProtocolError(f"{name} must be a boolean, got {value!r}.")
    return value


def _pad(raw: bytes | bytearray) -> bytes:
    if len(raw) > VENDOR_PACKET_SIZE:
        raise ProtocolError(f"Packet exceeds {VENDOR_PACKET_SIZE} bytes ({len(raw)}).")
    return bytes(raw) + b"\x00" * (VENDOR_PACKET_SIZE - len(raw))


def _check_resp_header(packet: bytes, expected_id: ReportId) -> None:
    if len(packet) < VENDOR_PACKET_SIZE:
        raise ProtocolError(
            f"Short response for 0x{expected_id:02X}: got {len(packet)} bytes, need {VENDOR_PACKET_SIZE}."
        )
    if packet[0] != int(expected_id):
        raise ProtocolError(f"Unexpected report ID 0x{packet[0]:02X}, expected 0x{expected_id:02X}.")
    if packet[1] != VENDOR_OK:
        raise ProtocolError(f"Device returned error status 0x{packet[1]:02X} for report 0x{expected_id:02X}.")


@dataclass(frozen=True)
class DeviceTelemetry:
    fw_major: int
    fw_minor: int
    fw_patch: int
    active_profile: str
    poll_rate_hz: int
    battery_pct: int
    voltage_mv: int
    current_ma: int
    charging: bool
    usb_power: bool
    battery_present: bool
    jack: str
    mic_muted: bool
    mic_active: bool
    usb_uac_enabled: bool
    volume: int
    uptime_ms: int
    gauge_valid: bool | None = None
    charger_valid: bool | None = None
    bt_state: int = 0
    bt_mode: int = 0
    bt_active_slot: int = 0
    bt_slot_valid_mask: int = 0
    bt_connected: bool = False
    audio_rt_state: int = 0
    persistence_mode: int = 0
    fault_mask: int = 0
    bt_fault_count: int = 0

    @property
    def fw_version(self) -> str:
        return f"{self.fw_major}.{self.fw_minor}.{self.fw_patch}"


@dataclass
class SufConfig:
    active_profile: str = "XINPUT"
    poll_rate_hz: int = 1000
    axis_invert_mask: int = 0
    stick_dz_left: int = 1600
    stick_dz_right: int = 1600
    stick_dz_mode: str = "CIRCULAR"
    stick_curve: str = "LINEAR"
    stick_sens_left: int = 100
    stick_sens_right: int = 100
    precision_scale_pct: int = 50
    trig_dz_left: int = 1024
    trig_dz_right: int = 1024
    stick_center: list[int] = field(default_factory=lambda: [2048, 2048, 2048, 2048])
    stick_halfspan: list[int] = field(default_factory=lambda: [1600, 1600, 1600, 1600])
    trig_idle_adc: list[int] = field(default_factory=lambda: [1740, 1740])
    trig_full_adc: list[int] = field(default_factory=lambda: [580, 580])
    remap: list[int] = field(default_factory=lambda: list(range(BTN_COUNT)))
    assistant_short_action: str = "MIC_MUTE"
    assistant_long_action: str = "PRECISION"
    capture_short_action: str = "LED_CYCLE"
    capture_long_action: str = "PROFILE_CYCLE"
    haptics_intensity_pct: int = 100
    haptics_profile: str = "LINEAR"
    led_mode: str = "SOLID"
    led_brightness_pct: int = 80
    auto_sleep_min: int = 15
    support_no_bat: bool = False
    mic_default_muted: bool = True
    usb_audio_enable: bool = False
    mic_muted: bool = True

    def validate(self) -> SufConfig:
        _check_enum("active_profile", self.active_profile, PROFILE_NAMES)
        if not _is_strict_int(self.poll_rate_hz) or self.poll_rate_hz not in POLL_RATES:
            raise ProtocolError(f"poll_rate_hz must be one of {POLL_RATES}, got {self.poll_rate_hz!r}.")
        _check_int("axis_invert_mask", self.axis_invert_mask, 0, 15)
        _check_int("stick_dz_left", self.stick_dz_left, 0, 15000)
        _check_int("stick_dz_right", self.stick_dz_right, 0, 15000)
        _check_enum("stick_dz_mode", self.stick_dz_mode, DZ_MODE_NAMES)
        _check_enum("stick_curve", self.stick_curve, CURVE_NAMES)
        _check_int("stick_sens_left", self.stick_sens_left, 50, 200)
        _check_int("stick_sens_right", self.stick_sens_right, 50, 200)
        _check_int("precision_scale_pct", self.precision_scale_pct, 10, 100)
        _check_int("trig_dz_left", self.trig_dz_left, 0, 30000)
        _check_int("trig_dz_right", self.trig_dz_right, 0, 30000)

        if not isinstance(self.stick_center, list) or len(self.stick_center) != 4:
            raise ProtocolError("stick_center must be a list of 4 integers.")
        if not isinstance(self.stick_halfspan, list) or len(self.stick_halfspan) != 4:
            raise ProtocolError("stick_halfspan must be a list of 4 integers.")
        for i in range(4):
            _check_int(f"stick_center[{i}]", self.stick_center[i], 0, 4095)
            _check_int(f"stick_halfspan[{i}]", self.stick_halfspan[i], 100, 4095)

        if not isinstance(self.trig_idle_adc, list) or len(self.trig_idle_adc) != 2:
            raise ProtocolError("trig_idle_adc must be a list of 2 integers.")
        if not isinstance(self.trig_full_adc, list) or len(self.trig_full_adc) != 2:
            raise ProtocolError("trig_full_adc must be a list of 2 integers.")
        for i in range(2):
            idle = _check_int(f"trig_idle_adc[{i}]", self.trig_idle_adc[i], 0, 4095)
            full = _check_int(f"trig_full_adc[{i}]", self.trig_full_adc[i], 0, 4095)
            if idle == full:
                raise ProtocolError(f"trig_idle_adc[{i}] and trig_full_adc[{i}] must differ.")

        if not isinstance(self.remap, list) or len(self.remap) != BTN_COUNT:
            raise ProtocolError(f"remap must be a list of {BTN_COUNT} button indices.")
        for i, target in enumerate(self.remap):
            if not _is_strict_int(target) or (target >= BTN_COUNT and target != BTN_IDX_NONE) or target < 0:
                raise ProtocolError(f"remap[{i}] must be in [0, {BTN_COUNT - 1}] or {BTN_IDX_NONE}, got {target!r}.")

        for field_name in (
            "assistant_short_action",
            "assistant_long_action",
            "capture_short_action",
            "capture_long_action",
        ):
            _check_enum(field_name, getattr(self, field_name), SPECIAL_ACTION_NAMES)

        _check_int("haptics_intensity_pct", self.haptics_intensity_pct, 0, 100)
        _check_enum("haptics_profile", self.haptics_profile, HAPTICS_PROFILE_NAMES)
        _check_enum("led_mode", self.led_mode, LED_MODE_NAMES)
        _check_int("led_brightness_pct", self.led_brightness_pct, 0, 100)
        _check_int("auto_sleep_min", self.auto_sleep_min, 0, 120)
        for flag in ("support_no_bat", "mic_default_muted", "usb_audio_enable", "mic_muted"):
            _check_bool(flag, getattr(self, flag))
        if self.usb_audio_enable or not self.mic_muted or not self.mic_default_muted:
            raise ProtocolError("Audio unavailable. Microphone must stay muted.")
        return self

    def to_dict(self) -> dict[str, Any]:
        self.validate()
        return asdict(self)

    @classmethod
    def from_dict(cls, raw: dict[str, Any]) -> SufConfig:
        if not isinstance(raw, dict):
            raise ProtocolError("Configuration payload must be a JSON object.")
        known = set(cls.__dataclass_fields__.keys())
        unknown = set(raw.keys()) - known
        if unknown:
            raise ProtocolError(f"Unknown configuration fields: {sorted(unknown)}.")
        defaults = asdict(cls())
        defaults.update(raw)
        # Copy mutable lists so caller mutations never alias.
        for list_key in ("stick_center", "stick_halfspan", "trig_idle_adc", "trig_full_adc", "remap"):
            if isinstance(defaults[list_key], list):
                defaults[list_key] = list(defaults[list_key])
        return cls(**defaults).validate()

    def export_profile_json(self, name: str = "default") -> str:
        payload = {"schema": SCHEMA_ID, "name": str(name), "config": self.to_dict()}
        return json.dumps(payload, indent=2)

    @classmethod
    def import_profile_json(cls, text: str) -> SufConfig:
        try:
            data = json.loads(text)
        except json.JSONDecodeError as exc:
            raise ProtocolError(f"Invalid profile JSON: {exc}") from exc
        if not isinstance(data, dict) or data.get("schema") != SCHEMA_ID:
            raise ProtocolError(f"Expected profile JSON with schema={SCHEMA_ID!r}.")
        cfg_raw = data.get("config")
        if not isinstance(cfg_raw, dict):
            raise ProtocolError("Profile JSON missing 'config' object.")
        return cls.from_dict(cfg_raw)


# --- 0xF0 INFO_TELEMETRY ---
def encode_info_get() -> bytes:
    return _pad(bytes((ReportId.INFO_TELEMETRY, VENDOR_OP_GET)))


def decode_info_response(packet: bytes) -> DeviceTelemetry:
    if len(packet) < 21:
        raise ProtocolError(
            f"Short response for 0x{ReportId.INFO_TELEMETRY:02X}: got {len(packet)} bytes, need at least 21."
        )
    if packet[0] != int(ReportId.INFO_TELEMETRY):
        raise ProtocolError(f"Unexpected report ID 0x{packet[0]:02X}, expected 0x{ReportId.INFO_TELEMETRY:02X}.")
    if packet[1] != VENDOR_OK:
        raise ProtocolError(f"Device returned error status 0x{packet[1]:02X} for report 0x{ReportId.INFO_TELEMETRY:02X}.")
    fw_major, fw_minor, fw_patch, prof_idx = packet[2], packet[3], packet[4], packet[5]
    poll_rate_hz, bat_pct, voltage_mv, current_ma = struct.unpack_from("<HBHh", packet, 6)
    bat_flags, jack_idx, audio_flags, volume = packet[13], packet[14], packet[15], packet[16]
    (uptime_ms,) = struct.unpack_from("<I", packet, 17)
    if prof_idx >= len(PROFILE_NAMES):
        raise ProtocolError(f"Invalid profile index {prof_idx} in 0xF0 telemetry.")
    if jack_idx >= len(JACK_STATE_NAMES):
        raise ProtocolError(f"Invalid jack state index {jack_idx} in 0xF0 telemetry.")
    ext = packet[40:49] if len(packet) >= 49 else b"\x00" * 9
    return DeviceTelemetry(
        fw_major=fw_major,
        fw_minor=fw_minor,
        fw_patch=fw_patch,
        active_profile=PROFILE_NAMES[prof_idx],
        poll_rate_hz=poll_rate_hz,
        battery_pct=bat_pct,
        voltage_mv=voltage_mv,
        current_ma=current_ma,
        charging=bool(bat_flags & 0x01),
        usb_power=bool(bat_flags & 0x02),
        battery_present=bool(bat_flags & 0x04),
        jack=JACK_STATE_NAMES[jack_idx],
        mic_muted=bool(audio_flags & 0x01),
        mic_active=bool(audio_flags & 0x02),
        usb_uac_enabled=bool(audio_flags & 0x04),
        volume=volume,
        uptime_ms=uptime_ms,
        gauge_valid=bool(bat_flags & 0x08) if (fw_major, fw_minor) >= (0, 2) else None,
        charger_valid=bool(bat_flags & 0x10) if (fw_major, fw_minor) >= (0, 2) else None,
        bt_state=ext[0],
        bt_mode=ext[1],
        bt_active_slot=ext[2],
        bt_slot_valid_mask=ext[3],
        bt_connected=bool(ext[4]),
        audio_rt_state=ext[5],
        persistence_mode=ext[6],
        fault_mask=ext[7],
        bt_fault_count=ext[8],
    )


# --- 0xF1 PROFILE_RATE ---
def encode_profile_rate_get() -> bytes:
    return _pad(bytes((ReportId.PROFILE_RATE, VENDOR_OP_GET)))


def encode_profile_rate_set(active_profile: str, poll_rate_hz: int) -> bytes:
    _check_enum("active_profile", active_profile, PROFILE_NAMES)
    if not _is_strict_int(poll_rate_hz) or poll_rate_hz not in POLL_RATES:
        raise ProtocolError(f"poll_rate_hz must be one of {POLL_RATES}, got {poll_rate_hz!r}.")
    return _pad(struct.pack("<BBBH", ReportId.PROFILE_RATE, VENDOR_OP_SET, PROFILE_NAMES.index(active_profile), poll_rate_hz))


def decode_profile_rate_response(packet: bytes) -> tuple[str, int]:
    _check_resp_header(packet, ReportId.PROFILE_RATE)
    prof_idx, rate = struct.unpack_from("<BH", packet, 2)
    if prof_idx >= len(PROFILE_NAMES):
        raise ProtocolError(f"Invalid profile index {prof_idx} in 0xF1 response.")
    if rate not in POLL_RATES:
        raise ProtocolError(f"Invalid poll_rate_hz {rate} in 0xF1 response.")
    return PROFILE_NAMES[prof_idx], rate


# --- 0xF2 STICK_CONFIG ---
def encode_stick_config_get() -> bytes:
    return _pad(bytes((ReportId.STICK_CONFIG, VENDOR_OP_GET)))


def encode_stick_config_set(cfg: SufConfig) -> bytes:
    cfg.validate()
    body = struct.pack(
        "<BBHHBBBBBHH4H4H2H2H",
        ReportId.STICK_CONFIG,
        VENDOR_OP_SET,
        cfg.stick_dz_left,
        cfg.stick_dz_right,
        DZ_MODE_NAMES.index(cfg.stick_dz_mode),
        CURVE_NAMES.index(cfg.stick_curve),
        cfg.stick_sens_left,
        cfg.stick_sens_right,
        cfg.precision_scale_pct,
        cfg.trig_dz_left,
        cfg.trig_dz_right,
        *cfg.stick_center,
        *cfg.stick_halfspan,
        *cfg.trig_idle_adc,
        *cfg.trig_full_adc,
    )
    return _pad(body + bytes((0x80 | cfg.axis_invert_mask,)))


def decode_stick_config_response(packet: bytes) -> dict[str, Any]:
    _check_resp_header(packet, ReportId.STICK_CONFIG)
    vals = struct.unpack_from("<HHBBBBBHH4H4H2H2H", packet, 2)
    dz_mode, curve = vals[2], vals[3]
    if dz_mode >= len(DZ_MODE_NAMES):
        raise ProtocolError(f"Invalid stick_dz_mode index {dz_mode}.")
    if curve >= len(CURVE_NAMES):
        raise ProtocolError(f"Invalid stick_curve index {curve}.")
    return {
        "axis_invert_mask": _check_int("axis_invert_mask", packet[39], 0, 15),
        "stick_dz_left": vals[0],
        "stick_dz_right": vals[1],
        "stick_dz_mode": DZ_MODE_NAMES[dz_mode],
        "stick_curve": CURVE_NAMES[curve],
        "stick_sens_left": vals[4],
        "stick_sens_right": vals[5],
        "precision_scale_pct": vals[6],
        "trig_dz_left": vals[7],
        "trig_dz_right": vals[8],
        "stick_center": list(vals[9:13]),
        "stick_halfspan": list(vals[13:17]),
        "trig_idle_adc": list(vals[17:19]),
        "trig_full_adc": list(vals[19:21]),
    }


# --- 0xF3 REMAP ---
def encode_remap_get() -> bytes:
    return _pad(bytes((ReportId.REMAP, VENDOR_OP_GET)))


def encode_remap_set(cfg: SufConfig) -> bytes:
    cfg.validate()
    body = bytes((
        ReportId.REMAP,
        VENDOR_OP_SET,
        *cfg.remap,
        SPECIAL_ACTION_NAMES.index(cfg.assistant_short_action),
        SPECIAL_ACTION_NAMES.index(cfg.assistant_long_action),
        SPECIAL_ACTION_NAMES.index(cfg.capture_short_action),
        SPECIAL_ACTION_NAMES.index(cfg.capture_long_action),
    ))
    return _pad(body)


def decode_remap_response(packet: bytes) -> dict[str, Any]:
    _check_resp_header(packet, ReportId.REMAP)
    remap = list(packet[2 : 2 + BTN_COUNT])
    actions = packet[2 + BTN_COUNT : 2 + BTN_COUNT + 4]
    for a in actions:
        if a >= len(SPECIAL_ACTION_NAMES):
            raise ProtocolError(f"Invalid special action index {a}.")
    return {
        "remap": remap,
        "assistant_short_action": SPECIAL_ACTION_NAMES[actions[0]],
        "assistant_long_action": SPECIAL_ACTION_NAMES[actions[1]],
        "capture_short_action": SPECIAL_ACTION_NAMES[actions[2]],
        "capture_long_action": SPECIAL_ACTION_NAMES[actions[3]],
    }


# --- 0xF4 HW_OPTIONS ---
def encode_hw_options_get() -> bytes:
    return _pad(bytes((ReportId.HW_OPTIONS, VENDOR_OP_GET)))


def encode_hw_options_set(cfg: SufConfig) -> bytes:
    cfg.validate()
    body = struct.pack(
        "<BBBBBBHBBBB",
        ReportId.HW_OPTIONS,
        VENDOR_OP_SET,
        cfg.haptics_intensity_pct,
        HAPTICS_PROFILE_NAMES.index(cfg.haptics_profile),
        LED_MODE_NAMES.index(cfg.led_mode),
        cfg.led_brightness_pct,
        cfg.auto_sleep_min,
        int(cfg.support_no_bat),
        int(cfg.mic_default_muted),
        int(cfg.usb_audio_enable),
        int(cfg.mic_muted),
    )
    return _pad(body)


def decode_hw_options_response(packet: bytes) -> dict[str, Any]:
    _check_resp_header(packet, ReportId.HW_OPTIONS)
    hap_pct, hap_prof, led_mode, led_pct, auto_sleep, no_bat, mic_def, usb_aud, mic_muted = struct.unpack_from(
        "<BBBBHBBBB", packet, 2
    )
    if hap_prof >= len(HAPTICS_PROFILE_NAMES):
        raise ProtocolError(f"Invalid haptics_profile index {hap_prof}.")
    if led_mode >= len(LED_MODE_NAMES):
        raise ProtocolError(f"Invalid led_mode index {led_mode}.")
    return {
        "haptics_intensity_pct": hap_pct,
        "haptics_profile": HAPTICS_PROFILE_NAMES[hap_prof],
        "led_mode": LED_MODE_NAMES[led_mode],
        "led_brightness_pct": led_pct,
        "auto_sleep_min": auto_sleep,
        "support_no_bat": bool(no_bat),
        "mic_default_muted": bool(mic_def),
        "usb_audio_enable": bool(usb_aud),
        "mic_muted": bool(mic_muted),
    }


# --- 0xF5 SELF_TEST ---
def encode_self_test(left: int, right: int, duration_ms: int = 300, led_pattern: int = 0) -> bytes:
    _check_int("left", left, 0, 65535)
    _check_int("right", right, 0, 65535)
    _check_int("duration_ms", duration_ms, 0, 2000)
    _check_int("led_pattern", led_pattern, 0, 255)
    return _pad(struct.pack("<BBHHHB", ReportId.SELF_TEST, VENDOR_OP_SET, left, right, duration_ms, led_pattern))


def decode_self_test_response(packet: bytes) -> bool:
    _check_resp_header(packet, ReportId.SELF_TEST)
    return packet[2] == 1


# --- 0xF6 PERSIST ---
def encode_persist_save() -> bytes:
    return _pad(bytes((ReportId.PERSIST, 0x01)))


def encode_persist_factory_reset() -> bytes:
    return _pad(struct.pack("<BBH", ReportId.PERSIST, 0x02, VENDOR_RESET_MAGIC))


def decode_persist_response(packet: bytes) -> str:
    _check_resp_header(packet, ReportId.PERSIST)
    return {0x01: "saved", 0x02: "factory_reset"}.get(packet[2], f"unknown_{packet[2]}")


# --- 0xF7 REBOOT ---
def encode_reboot(mode: str) -> bytes:
    if mode not in REBOOT_MODES:
        raise ProtocolError(f"mode must be one of {tuple(REBOOT_MODES)}, got {mode!r}.")
    return _pad(bytes((ReportId.REBOOT, REBOOT_MODES[mode])))


def decode_reboot_response(packet: bytes) -> str:
    _check_resp_header(packet, ReportId.REBOOT)
    inv = {v: k for k, v in REBOOT_MODES.items()}
    if packet[2] not in inv:
        raise ProtocolError(f"Invalid reboot mode {packet[2]} in 0xF7 response.")
    return inv[packet[2]]


# --- 0xF8 BT_AUDIO_DIAG ---
def encode_bt_audio_diag_get() -> bytes:
    return _pad(bytes((ReportId.BT_AUDIO_DIAG, 0x00)))


def encode_bt_slot_switch(slot: int) -> bytes:
    _check_int("slot", slot, 0, BT_SLOT_COUNT - 1)
    return _pad(bytes((ReportId.BT_AUDIO_DIAG, 0x01, slot)))


def encode_bt_slot_clear(slot: int) -> bytes:
    _check_int("slot", slot, 0, BT_SLOT_COUNT - 1)
    return _pad(bytes((ReportId.BT_AUDIO_DIAG, 0x02, slot)))


def encode_bt_clear_all() -> bytes:
    return _pad(bytes((ReportId.BT_AUDIO_DIAG, 0x03)))


def encode_bt_link_cmd(reconnect: bool) -> bytes:
    _check_bool("reconnect", reconnect)
    return _pad(bytes((ReportId.BT_AUDIO_DIAG, 0x04, int(reconnect))))


def decode_bt_audio_diag(packet: bytes) -> dict[str, Any]:
    _check_resp_header(packet, ReportId.BT_AUDIO_DIAG)
    slots: list[dict[str, Any]] = []
    for i in range(BT_SLOT_COUNT):
        off = 8 + i * 5
        valid, addr_type, profile_idx, b4, b5 = packet[off : off + 5]
        slots.append({
            "slot": i,
            "valid": bool(valid),
            "addr_type": addr_type,
            "profile": PROFILE_NAMES[profile_idx] if profile_idx < len(PROFILE_NAMES) else f"UNKNOWN_{profile_idx}",
            "addr_suffix": f"{b4:02X}:{b5:02X}",
        })
    playback_missing, playback_dropped, capture_dropped, feedback_q16 = struct.unpack_from("<4I", packet, 32)
    return {
        "bt_state": packet[2],
        "bt_mode": packet[3],
        "bt_active_slot": packet[4],
        "bt_slot_valid_mask": packet[5],
        "bt_connected": bool(packet[6]),
        "bt_fault_count": packet[7],
        "slots": slots,
        "audio_rt_state": packet[28],
        "audio_fault_count": packet[29],
        "persistence_mode": packet[30],
        "fault_mask": packet[31],
        "audio_playback_missing": playback_missing,
        "audio_playback_dropped": playback_dropped,
        "audio_capture_dropped": capture_dropped,
        "audio_feedback_q16": feedback_q16,
    }


def _decode_bt_cmd_byte(packet: bytes) -> int:
    _check_resp_header(packet, ReportId.BT_AUDIO_DIAG)
    return packet[2]


class MockConfigDevice:
    """In-memory emulator matching firmware/profiles/profile_suf_vendor.c."""

    def __init__(self, config: SufConfig | None = None) -> None:
        self.config = (config or SufConfig()).validate()
        self.battery_pct = 82
        self.voltage_mv = 4020
        self.current_ma = -120
        self.charging = False
        self.usb_power = True
        self.battery_present = True
        self.jack = "HEADSET_4POLE"
        self.volume = 42
        self.uptime_ms = 123456
        self.saved_count = 0
        self.factory_reset_count = 0
        self.last_reboot: str | None = None
        self.last_self_test: dict[str, int] | None = None
        self.bt_state = 4  # SUF_BT_STATE_READY
        self.bt_mode = 0   # SUF_BT_MODE_CLASSIC
        self.bt_active_slot = 0
        self.bt_connected = False
        self.bt_fault_count = 0
        self.bt_slots: list[dict[str, Any]] = [
            {"valid": 1, "addr_type": 0, "profile": 0, "bd_addr_tail": (0xA1, 0x01)},
            {"valid": 1, "addr_type": 1, "profile": 3, "bd_addr_tail": (0xB2, 0x02)},
            {"valid": 0, "addr_type": 0, "profile": 0, "bd_addr_tail": (0x00, 0x00)},
            {"valid": 0, "addr_type": 0, "profile": 0, "bd_addr_tail": (0x00, 0x00)},
        ]
        self.audio_rt_state = 0  # SUF_AUDIO_STATE_DISABLED_UNVERIFIED
        self.audio_fault_count = 0
        self.persistence_mode = 0  # 0 = volatile_ram
        self.fault_mask = 0
        self.audio_playback_missing = 0
        self.audio_playback_dropped = 0
        self.audio_capture_dropped = 0
        self.audio_feedback_q16 = 48 << 16
        self._queue: list[bytes] = []

    def _bt_slot_valid_mask(self) -> int:
        mask = 0
        for i, slot in enumerate(self.bt_slots):
            if slot["valid"]:
                mask |= 1 << i
        return mask

    def write(self, data: bytes) -> int:
        req = bytes(data)
        resp = self.handle_packet(req)
        self._queue.append(resp)
        return len(req)

    def read(self, size: int, timeout_ms: int = 1000) -> bytes:
        del timeout_ms
        if not self._queue:
            return b""
        return self._queue.pop(0)[:size]

    def _resp(self, report_id: int, status: int = VENDOR_OK, payload: bytes = b"") -> bytes:
        return _pad(bytes((report_id, status)) + payload)

    def handle_packet(self, req: bytes) -> bytes:
        if len(req) < 2:
            return _pad(bytes((0, VENDOR_ERR_CMD)))
        rid, op = req[0], req[1]
        c = self.config

        if rid == ReportId.INFO_TELEMETRY:
            bat_flags = int(self.charging) | (int(self.usb_power) << 1) | (int(self.battery_present) << 2)
            mic_active = bool(self.jack == "HEADSET_4POLE" and not c.mic_muted)
            aud_flags = int(c.mic_muted) | (int(mic_active) << 1) | (int(c.usb_audio_enable) << 2)
            payload = bytearray(struct.pack(
                "<BBBBHBHhBBBB I",
                0,
                8,
                0,
                PROFILE_NAMES.index(c.active_profile),
                c.poll_rate_hz,
                self.battery_pct,
                self.voltage_mv,
                self.current_ma,
                bat_flags,
                JACK_STATE_NAMES.index(self.jack),
                aud_flags,
                self.volume,
                self.uptime_ms,
            ))
            resp = bytearray(self._resp(rid, payload=bytes(payload)))
            resp[40:49] = bytes((
                self.bt_state,
                self.bt_mode,
                self.bt_active_slot,
                self._bt_slot_valid_mask(),
                int(self.bt_connected),
                self.audio_rt_state,
                self.persistence_mode,
                self.fault_mask,
                self.bt_fault_count,
            ))
            return bytes(resp)

        if rid == ReportId.PROFILE_RATE:
            if op == VENDOR_OP_SET:
                if len(req) < 5:
                    return self._resp(rid, VENDOR_ERR_ARG)
                prof_idx, rate = struct.unpack_from("<BH", req, 2)
                if prof_idx >= len(PROFILE_NAMES) or rate not in POLL_RATES:
                    return self._resp(rid, VENDOR_ERR_ARG)
                c.active_profile = PROFILE_NAMES[prof_idx]
                c.poll_rate_hz = rate
            return self._resp(rid, payload=struct.pack("<BH", PROFILE_NAMES.index(c.active_profile), c.poll_rate_hz))

        if rid == ReportId.STICK_CONFIG:
            if op == VENDOR_OP_SET:
                if len(req) < 39:
                    return self._resp(rid, VENDOR_ERR_ARG)
                vals = struct.unpack_from("<HHBBBBBHH4H4H2H2H", req, 2)
                dz_l, dz_r, dz_m, curve, sens_l, sens_r, prec, tdz_l, tdz_r = vals[:9]
                if (
                    dz_l > 15000 or dz_r > 15000
                    or dz_m >= len(DZ_MODE_NAMES) or curve >= len(CURVE_NAMES)
                    or not (50 <= sens_l <= 200) or not (50 <= sens_r <= 200)
                    or not (10 <= prec <= 100) or tdz_l > 30000 or tdz_r > 30000
                ):
                    return self._resp(rid, VENDOR_ERR_ARG)
                centers, spans = vals[9:13], vals[13:17]
                tidle, tfull = vals[17:19], vals[19:21]
                extension = req[39] if len(req) >= 40 else 0
                if extension and extension & 0xf0 != 0x80:
                    return self._resp(rid, VENDOR_ERR_ARG)
                mask = extension & 0xf if extension else c.axis_invert_mask
                try:
                    candidate = dataclasses.replace(
                        c, stick_dz_left=dz_l, stick_dz_right=dz_r,
                        stick_dz_mode=DZ_MODE_NAMES[dz_m], stick_curve=CURVE_NAMES[curve],
                        stick_sens_left=sens_l, stick_sens_right=sens_r,
                        precision_scale_pct=prec, trig_dz_left=tdz_l, trig_dz_right=tdz_r,
                        axis_invert_mask=mask, stick_center=list(centers),
                        stick_halfspan=list(spans), trig_idle_adc=list(tidle), trig_full_adc=list(tfull),
                    ).validate()
                except ProtocolError:
                    return self._resp(rid, VENDOR_ERR_ARG)
                self.config = c = candidate
            payload = struct.pack(
                "<HHBBBBBHH4H4H2H2H",
                c.stick_dz_left,
                c.stick_dz_right,
                DZ_MODE_NAMES.index(c.stick_dz_mode),
                CURVE_NAMES.index(c.stick_curve),
                c.stick_sens_left,
                c.stick_sens_right,
                c.precision_scale_pct,
                c.trig_dz_left,
                c.trig_dz_right,
                *c.stick_center,
                *c.stick_halfspan,
                *c.trig_idle_adc,
                *c.trig_full_adc,
            )
            return self._resp(rid, payload=payload + bytes((c.axis_invert_mask,)))

        if rid == ReportId.REMAP:
            if op == VENDOR_OP_SET:
                if len(req) < 2 + BTN_COUNT + 4:
                    return self._resp(rid, VENDOR_ERR_ARG)
                remap = list(req[2 : 2 + BTN_COUNT])
                actions = list(req[2 + BTN_COUNT : 2 + BTN_COUNT + 4])
                if any(v >= BTN_COUNT and v != BTN_IDX_NONE for v in remap):
                    return self._resp(rid, VENDOR_ERR_ARG)
                if any(a >= len(SPECIAL_ACTION_NAMES) for a in actions):
                    return self._resp(rid, VENDOR_ERR_ARG)
                c.remap = remap
                c.assistant_short_action = SPECIAL_ACTION_NAMES[actions[0]]
                c.assistant_long_action = SPECIAL_ACTION_NAMES[actions[1]]
                c.capture_short_action = SPECIAL_ACTION_NAMES[actions[2]]
                c.capture_long_action = SPECIAL_ACTION_NAMES[actions[3]]
            payload = bytes((
                *c.remap,
                SPECIAL_ACTION_NAMES.index(c.assistant_short_action),
                SPECIAL_ACTION_NAMES.index(c.assistant_long_action),
                SPECIAL_ACTION_NAMES.index(c.capture_short_action),
                SPECIAL_ACTION_NAMES.index(c.capture_long_action),
            ))
            return self._resp(rid, payload=payload)

        if rid == ReportId.HW_OPTIONS:
            if op == VENDOR_OP_SET:
                if req[9:12] != bytes([1, 0, 1]):
                    return self._resp(rid, VENDOR_ERR_ARG)
                hap_pct, hap_prof, led_m, led_pct, auto_sleep = struct.unpack_from("<BBBBH", req, 2)
                if (
                    hap_pct > 100 or hap_prof >= len(HAPTICS_PROFILE_NAMES)
                    or led_m >= len(LED_MODE_NAMES) or led_pct > 100 or auto_sleep > 120
                ):
                    return self._resp(rid, VENDOR_ERR_ARG)
                c.haptics_intensity_pct = hap_pct
                c.haptics_profile = HAPTICS_PROFILE_NAMES[hap_prof]
                c.led_mode = LED_MODE_NAMES[led_m]
                c.led_brightness_pct = led_pct
                c.auto_sleep_min = auto_sleep
                c.support_no_bat = bool(req[8])
                c.mic_default_muted = bool(req[9])
                c.usb_audio_enable = bool(req[10])
                if len(req) >= 12:
                    c.mic_muted = bool(req[11])
            payload = struct.pack(
                "<BBBBHBBBB",
                c.haptics_intensity_pct,
                HAPTICS_PROFILE_NAMES.index(c.haptics_profile),
                LED_MODE_NAMES.index(c.led_mode),
                c.led_brightness_pct,
                c.auto_sleep_min,
                int(c.support_no_bat),
                int(c.mic_default_muted),
                int(c.usb_audio_enable),
                int(c.mic_muted),
            )
            return self._resp(rid, payload=payload)

        if rid == ReportId.SELF_TEST:
            if len(req) < 9:
                return self._resp(rid, VENDOR_ERR_ARG)
            left, right, dur_ms, led_pat = struct.unpack_from("<HHHB", req, 2)
            if dur_ms > 2000 or op != VENDOR_OP_SET:
                return self._resp(rid, VENDOR_ERR_ARG)
            self.last_self_test = {"left": left, "right": right, "duration_ms": dur_ms, "led_pattern": led_pat}
            return self._resp(rid, payload=b"\x01")

        if rid == ReportId.PERSIST:
            if op == 0x01:
                self.saved_count += 1
                return self._resp(rid, payload=b"\x01")
            if op == 0x02:
                if len(req) < 4 or struct.unpack_from("<H", req, 2)[0] != VENDOR_RESET_MAGIC:
                    return self._resp(rid, VENDOR_ERR_ARG)
                self.config = SufConfig()
                self.factory_reset_count += 1
                return self._resp(rid, payload=b"\x02")
            return self._resp(rid, VENDOR_ERR_ARG)

        if rid == ReportId.REBOOT:
            inv = {v: k for k, v in REBOOT_MODES.items()}
            if op not in inv:
                return self._resp(rid, VENDOR_ERR_ARG)
            self.last_reboot = inv[op]
            return self._resp(rid, payload=bytes((op,)))

        if rid == ReportId.BT_AUDIO_DIAG:
            if op == 0x00:
                resp = bytearray(self._resp(rid))
                resp[2] = self.bt_state
                resp[3] = self.bt_mode
                resp[4] = self.bt_active_slot
                resp[5] = self._bt_slot_valid_mask()
                resp[6] = int(self.bt_connected)
                resp[7] = self.bt_fault_count
                for i, slot in enumerate(self.bt_slots):
                    off = 8 + i * 5
                    b4, b5 = slot["bd_addr_tail"]
                    resp[off : off + 5] = bytes((slot["valid"], slot["addr_type"], slot["profile"], b4, b5))
                resp[28] = self.audio_rt_state
                resp[29] = self.audio_fault_count
                resp[30] = self.persistence_mode
                resp[31] = self.fault_mask
                struct.pack_into(
                    "<4I",
                    resp,
                    32,
                    self.audio_playback_missing,
                    self.audio_playback_dropped,
                    self.audio_capture_dropped,
                    self.audio_feedback_q16,
                )
                return bytes(resp)
            if op == 0x01:
                if len(req) < 3 or req[2] >= BT_SLOT_COUNT:
                    return self._resp(rid, VENDOR_ERR_ARG)
                self.bt_active_slot = req[2]
                if self.bt_slots[req[2]]["valid"]:
                    self.bt_mode = 1 if self.bt_slots[req[2]]["addr_type"] else 0
                    self.bt_connected = True
                    self.bt_state = 6
                else:
                    self.bt_connected = False
                    self.bt_state = 4
                return self._resp(rid, payload=bytes((req[2],)))
            if op == 0x02:
                if len(req) < 3 or req[2] >= BT_SLOT_COUNT:
                    return self._resp(rid, VENDOR_ERR_ARG)
                self.bt_slots[req[2]] = {"valid": 0, "addr_type": 0, "profile": 0, "bd_addr_tail": (0, 0)}
                if self.bt_active_slot == req[2]:
                    self.bt_connected = False
                    self.bt_state = 4
                return self._resp(rid, payload=bytes((req[2],)))
            if op == 0x03:
                for i in range(BT_SLOT_COUNT):
                    self.bt_slots[i] = {"valid": 0, "addr_type": 0, "profile": 0, "bd_addr_tail": (0, 0)}
                self.bt_active_slot = 0
                self.bt_connected = False
                self.bt_state = 4
                return self._resp(rid, payload=b"\x01")
            if op == 0x04:
                if len(req) < 3 or req[2] not in (0, 1):
                    return self._resp(rid, VENDOR_ERR_ARG)
                if req[2] == 0:
                    self.bt_connected = False
                    self.bt_state = 4
                elif self.bt_slots[self.bt_active_slot]["valid"]:
                    self.bt_connected = True
                    self.bt_state = 6
                else:
                    self.bt_connected = False
                    self.bt_state = 5
                return self._resp(rid, payload=bytes((req[2],)))
            return self._resp(rid, VENDOR_ERR_ARG)

        return self._resp(rid, VENDOR_ERR_CMD)


class SufConfigClient:
    """High-level client over HidTransport or MockConfigDevice."""

    def __init__(self, transport: PacketTransport) -> None:
        self.transport = transport

    def _transact(self, packet: bytes, timeout_ms: int = 1000) -> bytes:
        self.transport.write(packet)
        return bytes(self.transport.read(VENDOR_PACKET_SIZE, timeout_ms))

    def get_info(self) -> DeviceTelemetry:
        return decode_info_response(self._transact(encode_info_get()))

    def read_config(self) -> SufConfig:
        profile, rate = decode_profile_rate_response(self._transact(encode_profile_rate_get()))
        stick = decode_stick_config_response(self._transact(encode_stick_config_get()))
        remap = decode_remap_response(self._transact(encode_remap_get()))
        hw = decode_hw_options_response(self._transact(encode_hw_options_get()))
        return SufConfig(active_profile=profile, poll_rate_hz=rate, **stick, **remap, **hw).validate()

    def write_config(self, cfg: SufConfig, *, save: bool = False) -> SufConfig:
        cfg.validate()
        stick = decode_stick_config_response(self._transact(encode_stick_config_set(cfg)))
        if stick["axis_invert_mask"] != cfg.axis_invert_mask:
            raise ProtocolError("The controller did not apply the requested axis inversion.")
        remap = decode_remap_response(self._transact(encode_remap_set(cfg)))
        hw = decode_hw_options_response(self._transact(encode_hw_options_set(cfg)))
        # A profile/rate change can disconnect this HID path after its ACK.
        profile, rate = decode_profile_rate_response(
            self._transact(encode_profile_rate_set(cfg.active_profile, cfg.poll_rate_hz))
        )
        applied = SufConfig(active_profile=profile, poll_rate_hz=rate, **stick, **remap, **hw).validate()
        if save:
            self.save()
        return applied

    def self_test(self, left: int, right: int, duration_ms: int = 300, led_pattern: int = 0) -> bool:
        return decode_self_test_response(self._transact(encode_self_test(left, right, duration_ms, led_pattern)))

    def save(self) -> str:
        return decode_persist_response(self._transact(encode_persist_save()))

    def factory_reset(self) -> str:
        return decode_persist_response(self._transact(encode_persist_factory_reset()))

    def reboot(self, mode: str) -> str:
        return decode_reboot_response(self._transact(encode_reboot(mode)))

    def get_bt_audio_diag(self) -> dict[str, Any]:
        return decode_bt_audio_diag(self._transact(encode_bt_audio_diag_get()))

    def switch_bt_slot(self, slot: int) -> int:
        return _decode_bt_cmd_byte(self._transact(encode_bt_slot_switch(slot)))

    def clear_bt_slot(self, slot: int) -> int:
        return _decode_bt_cmd_byte(self._transact(encode_bt_slot_clear(slot)))

    def clear_all_bt_slots(self) -> bool:
        return _decode_bt_cmd_byte(self._transact(encode_bt_clear_all())) == 1

    def set_bt_link(self, reconnect: bool) -> bool:
        return _decode_bt_cmd_byte(self._transact(encode_bt_link_cmd(reconnect))) == int(reconnect)
