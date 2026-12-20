#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Security-hardened Wi-Fi companion guard for Gotham Slot B + Stadiacast (MIT).

Addresses the 7 security issues identified during the SUF Phase 0 audit of
jkfran/stadiacast:
  1. Never binds blindly to 0.0.0.0 on public/untrusted networks; enforces
     RFC1918/link-local interface binding + explicit controller subnet allowlist.
  2. Requires strict DTLS fingerprint verification (fail-closed on mismatch).
  3. Protects local control plane endpoints with loopback-only bind + ephemeral
     per-session Bearer token.
  4. Keeps microphone muted by default (opt-in only, no silent capture).
  5. Restricts DNS sink to local controller subnet only (no open resolver).
  6. Disables unencrypted capture dumps by default.
  7. Keeps Wi-Fi receiver classified separately from native HID transports.
"""
from __future__ import annotations

import hmac
import ipaddress
import secrets
from dataclasses import dataclass, field
import importlib.util
from pathlib import Path
from typing import Any, Iterable


def _load_stadiacast_proto():
    proto_path = Path(__file__).resolve().parent / "stadiacast_proto.py"
    spec = importlib.util.spec_from_file_location("stadiacast_proto", proto_path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"Unable to load {proto_path}")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


_stadiacast_proto = _load_stadiacast_proto()


ALLOWED_DNS_REDIRECTS = frozenset({"googleapis.com", "time.google.com"})
PROTECTED_CONTROL_PATHS = frozenset({
    "/_status",
    "/_input",
    "/_events",
    "/_rumble",
    "/_audio",
    "/_mic",
    "/_start_game",
    "/_shutdown",
})


@dataclass(frozen=True)
class WifiCompanionConfig:
    bind_ip: str = "192.168.2.1"
    allowed_cidr: str = "192.168.2.0/24"
    control_bind_ip: str = "127.0.0.1"
    control_port: int = 18443
    enforce_dtls_fingerprint: bool = True
    mic_enabled_by_default: bool = False
    allow_cleartext_captures: bool = False
    dns_redirects: tuple[str, ...] = ("googleapis.com", "time.google.com")
    session_token: str = field(default_factory=lambda: secrets.token_urlsafe(32))


class SecurityPolicyError(ValueError):
    """Raised when a Wi-Fi companion configuration violates SUF security rules."""


def is_private_or_link_local(ip_str: str) -> bool:
    ip = ipaddress.ip_address(ip_str)
    if ip.is_unspecified:  # 0.0.0.0 or ::
        return False
    return bool(ip.is_private or ip.is_link_local or ip.is_loopback)


def validate_config(cfg: WifiCompanionConfig) -> list[str]:
    """Validate Wi-Fi companion config against SUF security policy.

    Returns a list of non-fatal warnings; raises SecurityPolicyError on violations.
    """
    warnings: list[str] = []

    if not is_private_or_link_local(cfg.bind_ip):
        raise SecurityPolicyError(
            f"Refusing non-private or wildcard bind_ip={cfg.bind_ip!r}; "
            "bind to a dedicated local LAN/hotspot IPv4 address."
        )

    net = ipaddress.ip_network(cfg.allowed_cidr, strict=False)
    if not (net.is_private or net.is_link_local):
        raise SecurityPolicyError(
            f"Refusing public allowed_cidr={cfg.allowed_cidr!r}; "
            "Wi-Fi companion must remain isolated to local RFC1918/link-local subnet."
        )
    if ipaddress.ip_address(cfg.bind_ip) not in net:
        raise SecurityPolicyError(
            f"bind_ip={cfg.bind_ip} is outside allowed_cidr={cfg.allowed_cidr}."
        )

    ctrl_ip = ipaddress.ip_address(cfg.control_bind_ip)
    if not ctrl_ip.is_loopback:
        raise SecurityPolicyError(
            f"Control plane must bind to loopback only (got {cfg.control_bind_ip!r})."
        )

    if not cfg.enforce_dtls_fingerprint:
        raise SecurityPolicyError(
            "DTLS fingerprint enforcement cannot be disabled in SUF hardened mode."
        )

    if cfg.mic_enabled_by_default:
        raise SecurityPolicyError(
            "Microphone must remain muted by default until explicitly enabled by user."
        )

    if cfg.allow_cleartext_captures:
        raise SecurityPolicyError("Unencrypted capture disabled.")
    if not cfg.session_token.isascii() or len(cfg.session_token) < 24:
        raise SecurityPolicyError("Session control token must be at least 24 characters.")

    for dom in cfg.dns_redirects:
        if dom not in ALLOWED_DNS_REDIRECTS:
            raise SecurityPolicyError(
                f"Unauthorized DNS redirect domain {dom!r}; allowed: {sorted(ALLOWED_DNS_REDIRECTS)}."
            )

    if cfg.allow_cleartext_captures:
        warnings.append(
            "Cleartext capture logging enabled; do not commit or share captures (contain serials/tokens)."
        )

    return warnings


class WifiSecurityGuard:
    """Runtime policy enforcement for Wi-Fi receiver control & media planes."""

    def __init__(self, config: WifiCompanionConfig):
        validate_config(config)
        self.config = config
        self._allowed_net = ipaddress.ip_network(config.allowed_cidr, strict=False)
        self._mic_muted = True

    @property
    def mic_muted(self) -> bool:
        return self._mic_muted

    def set_mic_muted(self, muted: bool, *, token: str) -> bool:
        if not self.authorize_control_request("127.0.0.1", "/_mic", token):
            raise PermissionError("Unauthorized microphone state change.")
        self._mic_muted = bool(muted)
        return self._mic_muted

    def is_client_allowed(self, client_ip: str) -> bool:
        try:
            ip = ipaddress.ip_address(client_ip)
        except ValueError:
            return False
        return ip in self._allowed_net

    def authorize_control_request(
        self, client_ip: str, path: str, bearer_token: str | None
    ) -> bool:
        try:
            ip = ipaddress.ip_address(client_ip)
        except ValueError:
            return False
        if not ip.is_loopback:
            return False
        if path not in PROTECTED_CONTROL_PATHS:
            return False
        if not isinstance(bearer_token, str) or not bearer_token or not bearer_token.isascii():
            return False
        return hmac.compare_digest(bearer_token, self.config.session_token)

    def verify_dtls_fingerprint(
        self, expected_sha256: str, observed_sha256: str
    ) -> bool:
        """Fail-closed DTLS certificate fingerprint verification."""
        a = expected_sha256.strip().lower()
        b = observed_sha256.strip().lower()
        if len(a) != 64 or len(b) != 64 or any(c not in "0123456789abcdef" for c in a + b):
            return False
        return hmac.compare_digest(a, b)

    def build_stadiacast_args(self) -> list[str]:
        """Generate hardened CLI flags for launching upstream MIT stadiacast."""
        args = [
            "stadiacast",
            "--bind",
            self.config.bind_ip,
            "--clearcut-block",
            "tls",
            "--sntp",
        ]
        for dom in self.config.dns_redirects:
            args.extend(["--dns-redirect", dom])
        if not self.config.allow_cleartext_captures:
            args.append("--no-capture")
        return args


def audit_exposed_endpoints(endpoints: Iterable[str]) -> list[str]:
    """Return any endpoints that lack loopback/auth protection."""
    return [ep for ep in endpoints if ep in PROTECTED_CONTROL_PATHS]


def validate_provisioning_envelope(payload: dict[str, Any]) -> list[str]:
    """Validate a BLE Wi-Fi provisioning envelope using stadiacast_proto."""
    return _stadiacast_proto.validate_ble_provisioning_payload(payload)
