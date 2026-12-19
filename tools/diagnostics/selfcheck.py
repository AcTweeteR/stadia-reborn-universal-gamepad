"""Cross-platform post-flash self-check (USB enumeration + macOS/Linux audio endpoint)."""

from __future__ import annotations

import platform
import subprocess
from dataclasses import dataclass
from typing import Iterable

PROFILE_TARGETS: dict[str, tuple[int, int, bool, tuple[str, ...]]] = {
    # profile: (vid, pid, expects_audio, audio_match_tokens)
    "oem": (0x18D1, 0x9400, True, ("stadia",)),
    "stadia": (0x18D1, 0x9400, True, ("stadia",)),
    "xbox": (0x045E, 0x02F0, True, ("xbox", "stadia")),
    "xbox_audio": (0x045E, 0x02F0, True, ("xbox", "stadia")),
    "xusb": (0x045E, 0x028E, False, ()),
    "xbox_v23": (0x045E, 0x02B2, True, ("xbox", "stadia")),
    "switch_pro": (0x057E, 0x2009, False, ()),
    "ds4": (0x054C, 0x09CC, False, ()),
    "suf": (0x1209, 0x945F, False, ()),
    "sdp": (0x1FC9, 0x0135, False, ()),
    "flashloader": (0x15A2, 0x0073, False, ()),
}


@dataclass(frozen=True)
class SelfCheckResult:
    ok: bool
    profile: str
    expected_vid_pid: str
    usb_found: bool
    audio_required: bool
    audio_found: bool | None
    platform_name: str
    details: list[str]


def _check_audio_endpoint(tokens: tuple[str, ...], system_name: str) -> tuple[bool | None, str]:
    if system_name == "Darwin":
        cmd = ["system_profiler", "SPAudioDataType"]
    elif system_name == "Linux":
        cmd = ["aplay", "-l"]
    else:
        return None, f"Audio endpoint probe skipped on unsupported OS: {system_name}"

    try:
        proc = subprocess.run(cmd, capture_output=True, text=True, timeout=10, check=False)
    except FileNotFoundError:
        return None, f"Audio probe command not available: {cmd[0]}"
    except subprocess.TimeoutExpired:
        return None, f"Audio probe timed out: {cmd[0]}"

    if proc.returncode:
        return None, f"{cmd[0]} rc={proc.returncode}"
    haystack = proc.stdout.lower()
    matched = any(tok.lower() in haystack for tok in tokens)
    return matched, f"{cmd[0]} rc={proc.returncode} matched={matched}"


def run_selfcheck(
    expected_profile: str,
    *,
    mock: bool = False,
    devices: Iterable[object] | None = None,
) -> SelfCheckResult:
    """Verify post-flash USB enumeration and optional host audio endpoint presence."""
    key = expected_profile.lower()
    if key not in PROFILE_TARGETS:
        raise ValueError(f"Unknown profile '{expected_profile}'. Known: {sorted(PROFILE_TARGETS)}")

    vid, pid, needs_audio, tokens = PROFILE_TARGETS[key]
    vid_pid = f"{vid:04X}:{pid:04X}"
    sys_name = platform.system()
    details: list[str] = []

    if mock:
        details.append(f"[mock] Verified USB target {vid_pid} for profile '{key}'.")
        audio_ok: bool | None = True if needs_audio else None
        if needs_audio:
            details.append(f"[mock] Verified audio endpoint matching {tokens}.")
        return SelfCheckResult(
            ok=True,
            profile=key,
            expected_vid_pid=vid_pid,
            usb_found=True,
            audio_required=needs_audio,
            audio_found=audio_ok,
            platform_name=sys_name,
            details=details,
        )

    usb_found = False
    if devices is not None:
        usb_found = any(getattr(d, "vid", None) == vid and getattr(d, "pid", None) == pid for d in devices)
    else:
        import hid  # type: ignore

        usb_found = any(
            int(info.get("vendor_id", 0)) == vid and int(info.get("product_id", 0)) == pid
            for info in hid.enumerate()
        )
    details.append(f"USB {vid_pid} enumerated={usb_found}")

    audio_found: bool | None = None
    if needs_audio:
        audio_found, note = _check_audio_endpoint(tokens, sys_name)
        details.append(note)

    ok = usb_found and (not needs_audio or audio_found is True)
    return SelfCheckResult(
        ok=ok,
        profile=key,
        expected_vid_pid=vid_pid,
        usb_found=usb_found,
        audio_required=needs_audio,
        audio_found=audio_found,
        platform_name=sys_name,
        details=details,
    )
