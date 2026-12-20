# SPDX-License-Identifier: MIT
"""Process-isolated runner for optional external GPL-3.0 nxp-sdp-overrun helper.

SUF core stays 100% MIT: nxp-sdp-overrun is never imported in-process or vendored.
"""

from __future__ import annotations

import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Callable

from .safety import SafetyError
from .sdp import SdpClient
from .usb_ids import HAB_STATUS_OPEN

REPO_ROOT = Path(__file__).resolve().parents[2]
DEFAULT_OVERRUN_SCRIPT = REPO_ROOT / "third_party" / "nxp-sdp-overrun" / "main.py"

GPL_NOTICE = (
    "EXTERNAL COMPONENT NOTICE: nxp-sdp-overrun is GPL-3.0-only and is disabled as a "
    "separate OS subprocess. It is NOT bundled with or linked into MIT-licensed SUF."
)


@dataclass(frozen=True)
class UnlockResult:
    mode: str  # "romc" | "permanent"
    hab_before: int
    already_unlocked: bool
    invoked_external: bool
    dry_run: bool
    command: list[str]
    returncode: int | None
    stdout: str
    stderr: str
    notice: str = GPL_NOTICE


def run_unlock(
    sdp_client: SdpClient,
    *,
    permanent: bool = False,
    confirm_token: str | None = None,
    overrun_script: str | Path | None = None,
    dry_run: bool = False,
    runner: Callable[..., subprocess.CompletedProcess[str]] | None = None,
) -> UnlockResult:
    """Check live HAB state first; invoke external nxp-sdp-overrun only if HAB is CLOSED."""
    mode = "permanent" if permanent else "romc"
    hab_before = sdp_client.error_status()

    # Never re-run an irreversible burn or redundant bypass when already unlocked.
    if hab_before == HAB_STATUS_OPEN:
        return UnlockResult(
            mode=mode,
            hab_before=hab_before,
            already_unlocked=True,
            invoked_external=False,
            dry_run=dry_run,
            command=[],
            returncode=0,
            stdout="HAB already OPEN (0x56787856 / FR Blank); skipping unlock.",
            stderr="",
        )

    if permanent and confirm_token != "REOPEN":
        raise SafetyError(
            "Permanent FIELD_RETURN eFuse burn is irreversible; pass confirm_token='REOPEN'."
        )

    script_path = Path(overrun_script) if overrun_script is not None else DEFAULT_OVERRUN_SCRIPT
    cmd = [sys.executable, str(script_path)]
    if permanent:
        cmd.append("--permanent")

    if dry_run:
        return UnlockResult(
            mode=mode,
            hab_before=hab_before,
            already_unlocked=False,
            invoked_external=False,
            dry_run=True,
            command=cmd,
            returncode=0,
            stdout=f"[dry-run] Would execute isolated subprocess: {' '.join(cmd)}",
            stderr="",
        )

    if runner is None:
        raise SafetyError("External execution disabled in experimental builds.")
    if not script_path.is_file():
        raise FileNotFoundError(
            f"External GPL-3.0 helper not found at {script_path}. "
            "Obtain tchebb/nxp-sdp-overrun separately or pass --overrun-path."
        )

    proc = runner(
        cmd,
        input="REOPEN\n" if permanent else None,
        text=True,
        capture_output=True,
        check=False,
    )
    return UnlockResult(
        mode=mode,
        hab_before=hab_before,
        already_unlocked=False,
        invoked_external=True,
        dry_run=False,
        command=cmd,
        returncode=proc.returncode,
        stdout=proc.stdout or "",
        stderr=proc.stderr or "",
    )
