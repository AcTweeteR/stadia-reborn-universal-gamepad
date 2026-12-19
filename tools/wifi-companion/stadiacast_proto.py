# SPDX-License-Identifier: MIT
"""Gotham Wi-Fi / StadiaCast protocol validator and frame parser (MIT, pure stdlib)."""

from __future__ import annotations

import base64
import binascii
import struct
from typing import Any

FAST_PAIR_UUID = 0xFE2C
SETUP_SERVICE_UUID = 0xFEA0
WPA2_AUTH_PSK = 7
WPA2_CIPHER_AES = 4
CLEARCUT_SNI = "play.googleapis.com"
RSA_2048_ENVELOPE_BYTES = 256
WIRE_HEADER2_SIZE = 8
MAX_GAMEPAD_VARINT_BYTES = 5
MAX_GAMEPAD_DELTAS = 32


def validate_ble_provisioning_payload(payload: dict[str, Any]) -> list[str]:
    """Validate a BLE Wi-Fi provisioning envelope; returns list of policy errors.

    Requires WPA2-PSK (auth=7) + AES/CCMP (cipher=4) and a 256-byte base64
    RSA-2048 PKCS#1 v1.5 `enc_passwd` envelope. Rejects plaintext passwords
    and legacy/unsupported auth or cipher modes (WEP/WPA3/PMF).
    """
    errors: list[str] = []
    if not isinstance(payload, dict):
        return ["Payload must be a JSON object."]

    # Reject any plaintext credential or disallowed security flags.
    for forbidden in ("password", "passwd", "psk", "passphrase", "plaintext_password"):
        if forbidden in payload:
            errors.append(f"Plaintext credential field {forbidden!r} is forbidden.")
    for pmf_key in ("pmf", "pmf_required", "ieee80211w", "wpa3", "sae"):
        if payload.get(pmf_key):
            errors.append(f"Unsupported mode {pmf_key!r}; Gotham expects WPA2-PSK/AES without PMF/WPA3.")

    ssid = payload.get("ssid")
    if not isinstance(ssid, str) or not ssid.strip() or len(ssid.encode("utf-8")) > 32:
        errors.append("Field 'ssid' must be a non-empty UTF-8 string (<= 32 bytes).")

    wpa_auth = payload.get("wpa_auth")
    if isinstance(wpa_auth, bool) or wpa_auth != WPA2_AUTH_PSK:
        errors.append(f"Field 'wpa_auth' must be {WPA2_AUTH_PSK} (WPA2-PSK), got {wpa_auth!r}.")

    wpa_cipher = payload.get("wpa_cipher")
    if isinstance(wpa_cipher, bool) or wpa_cipher != WPA2_CIPHER_AES:
        errors.append(f"Field 'wpa_cipher' must be {WPA2_CIPHER_AES} (AES/CCMP), got {wpa_cipher!r}.")

    enc_passwd = payload.get("enc_passwd")
    if not isinstance(enc_passwd, str) or not enc_passwd.strip():
        errors.append("Field 'enc_passwd' must be a non-empty base64 string.")
    else:
        try:
            raw = base64.b64decode(enc_passwd, validate=True)
        except (binascii.Error, ValueError) as exc:
            errors.append(f"Field 'enc_passwd' is not valid base64: {exc}")
        else:
            if len(raw) != RSA_2048_ENVELOPE_BYTES:
                errors.append(
                    f"Field 'enc_passwd' must decode to {RSA_2048_ENVELOPE_BYTES} bytes "
                    f"(RSA-2048 PKCS#1 v1.5 envelope), got {len(raw)}."
                )

    return errors


def check_clearcut_tls_sni(server_name: str) -> str:
    """Return TLS routing action for Clearcut telemetry suppression."""
    host = (server_name or "").strip().lower().rstrip(".")
    if host == CLEARCUT_SNI:
        return "fail_fast_tls_alert"
    return "allow_local"


def parse_wire_header2(data: bytes) -> dict[str, Any]:
    """Parse and validate an 8-byte StadiaCast WireHeader2 frame prefix.

    Layout (big-endian network order):
      byte 0:    version (must be 2)
      byte 1:    msg_type
      bytes 2-3: flags (uint16)
      bytes 4-5: seq (uint16)
      bytes 6-7: payload_len (uint16)
    """
    if not isinstance(data, (bytes, bytearray)) or len(data) < WIRE_HEADER2_SIZE:
        raise ValueError(f"WireHeader2 requires at least {WIRE_HEADER2_SIZE} bytes.")
    version, msg_type, flags, seq, payload_len = struct.unpack_from(">BBHHH", data, 0)
    if version != 2:
        raise ValueError(f"Unsupported WireHeader2 version {version}; expected 2.")
    total_available = len(data) - WIRE_HEADER2_SIZE
    if payload_len > total_available:
        raise ValueError(
            f"Truncated WireHeader2 frame: header declares {payload_len} bytes, "
            f"only {total_available} bytes follow."
        )
    return {
        "version": version,
        "msg_type": msg_type,
        "flags": flags,
        "seq": seq,
        "payload_len": payload_len,
        "payload": bytes(data[WIRE_HEADER2_SIZE : WIRE_HEADER2_SIZE + payload_len]),
    }


def _read_uvarint(data: bytes, offset: int) -> tuple[int, int]:
    value = 0
    shift = 0
    for i in range(MAX_GAMEPAD_VARINT_BYTES):
        if offset + i >= len(data):
            raise ValueError("Truncated varint in gamepad delta stream.")
        byte = data[offset + i]
        value |= (byte & 0x7F) << shift
        if (byte & 0x80) == 0:
            return value, offset + i + 1
        shift += 7
    raise ValueError("Varint exceeds 5-byte bound in gamepad delta stream.")


def decode_gamepad_v2_delta(data: bytes) -> dict[str, Any]:
    """Decode a bounded sparse varint gamepad v2 delta payload.

    Accepts either raw delta payload bytes `(field_id, zigzag_val)` repeated
    or a full WireHeader2-prefixed frame when len >= 8 and version == 2.
    Format: sequence of unsigned varint pairs `(field_id, raw_value)` where
    `field_id` is decoded as sparse field index (0..31) and `raw_value` uses
    ZigZag encoding for signed delta or raw unsigned depending on consumer.
    """
    if not isinstance(data, (bytes, bytearray)):
        raise ValueError("Delta input must be bytes.")
    payload = bytes(data)
    if not payload:
        return {"fields": {}, "count": 0, "consumed": 0}

    offset = 0
    fields: dict[str, int] = {}
    count = 0
    while offset < len(payload):
        if count >= MAX_GAMEPAD_DELTAS:
            raise ValueError(f"Gamepad delta stream exceeds {MAX_GAMEPAD_DELTAS} entries.")
        field_id, offset = _read_uvarint(payload, offset)
        if field_id > 31:
            raise ValueError(f"Invalid gamepad delta field_id {field_id} (expected 0..31).")
        raw_val, offset = _read_uvarint(payload, offset)
        # ZigZag decode helper for signed delta values.
        signed_val = (raw_val >> 1) ^ -(raw_val & 1)
        fields[str(field_id)] = signed_val
        count += 1

    return {"fields": fields, "count": count, "consumed": offset}
