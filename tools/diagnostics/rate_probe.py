# SPDX-License-Identifier: MIT
"""HID input report polling-rate and jitter probe."""

from __future__ import annotations

import statistics
import time
from dataclasses import dataclass
from typing import Sequence


@dataclass(frozen=True)
class RateStats:
    expected_hz: float
    sample_count: int
    interval_count: int
    mean_hz: float
    median_ms: float
    p95_ms: float
    p99_ms: float
    jitter_mad_ms: float
    min_ms: float
    max_ms: float
    dropped_count: int


def _percentile(sorted_vals: list[float], pct: float) -> float:
    if not sorted_vals:
        return 0.0
    if len(sorted_vals) == 1:
        return sorted_vals[0]
    rank = (pct / 100.0) * (len(sorted_vals) - 1)
    lo = int(rank)
    hi = min(lo + 1, len(sorted_vals) - 1)
    frac = rank - lo
    return sorted_vals[lo] + frac * (sorted_vals[hi] - sorted_vals[lo])


def compute_rate_stats(timestamps_ns: Sequence[int], expected_hz: float = 1000.0) -> RateStats:
    """Compute polling-rate summary statistics from monotonic nanosecond timestamps."""
    if expected_hz <= 0:
        raise ValueError("expected_hz must be positive.")
    if len(timestamps_ns) < 2:
        raise ValueError("At least 2 timestamps are required to compute polling rate stats.")

    intervals_ms = [(timestamps_ns[i] - timestamps_ns[i - 1]) / 1_000_000.0 for i in range(1, len(timestamps_ns))]
    if any(dt <= 0 for dt in intervals_ms):
        raise ValueError("Timestamps must be strictly increasing.")

    sorted_ms = sorted(intervals_ms)
    mean_ms = statistics.fmean(intervals_ms)
    median_ms = statistics.median(sorted_ms)
    mad_ms = statistics.median([abs(dt - median_ms) for dt in sorted_ms])
    drop_threshold_ms = 2.0 * (1000.0 / expected_hz)
    dropped = sum(1 for dt in intervals_ms if dt > drop_threshold_ms)

    return RateStats(
        expected_hz=expected_hz,
        sample_count=len(timestamps_ns),
        interval_count=len(intervals_ms),
        mean_hz=1000.0 / mean_ms,
        median_ms=median_ms,
        p95_ms=_percentile(sorted_ms, 95.0),
        p99_ms=_percentile(sorted_ms, 99.0),
        jitter_mad_ms=mad_ms,
        min_ms=sorted_ms[0],
        max_ms=sorted_ms[-1],
        dropped_count=dropped,
    )


def probe_hid_device(
    vid: int,
    pid: int,
    duration_s: float = 3.0,
    expected_hz: float = 1000.0,
    report_size: int = 64,
) -> RateStats:
    """Measure live HID input report rate via hidapi."""
    import hid  # type: ignore

    dev = hid.device()
    dev.open(vid, pid)
    timestamps_ns: list[int] = []
    try:
        deadline = time.perf_counter() + duration_s
        while time.perf_counter() < deadline:
            data = dev.read(report_size, 50)
            if data:
                timestamps_ns.append(time.perf_counter_ns())
    finally:
        dev.close()
    return compute_rate_stats(timestamps_ns, expected_hz=expected_hz)
