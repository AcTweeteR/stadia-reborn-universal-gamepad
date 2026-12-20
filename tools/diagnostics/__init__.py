# SPDX-License-Identifier: MIT
"""SUF host diagnostics: HID polling rate probe and post-flash self-check (MIT)."""

from .rate_probe import RateStats, compute_rate_stats, probe_hid_device
from .selfcheck import SelfCheckResult, run_selfcheck

__all__ = [
    "RateStats",
    "SelfCheckResult",
    "compute_rate_stats",
    "probe_hid_device",
    "run_selfcheck",
]
