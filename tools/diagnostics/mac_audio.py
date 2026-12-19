# SPDX-License-Identifier: MIT
"""Enumerate macOS audio capabilities, never open a stream or return device names."""
from __future__ import annotations

import json
import re
import subprocess
import sys
import threading

_lock = threading.Lock()


def summarize_audio(inventory):
    def number(row, field, limit):
        value = str(row.get("coreaudio_device_" + field, "")).strip()
        match = re.fullmatch(r"([0-9]{1,6})(?:[.]0+)?(?: Hz)?", value)
        return int(match[1]) if match and 0 < int(match[1]) <= limit else None

    endpoints = []
    other_usb = 0
    groups = inventory.get("SPAudioDataType")
    if not isinstance(groups, list):
        raise ValueError("unrecognized audio inventory")
    for group in groups:
        for device in group.get("_items", []):
            bus = str(device.get("coreaudio_device_transport", "")).lower()
            usb = bus in ("usb", "coreaudio_device_type_usb")
            if not re.search(r"\b(stadia|suf)\b", str(device.get("_name", "")), re.I):
                other_usb += int(usb)
                continue
            endpoints.append(dict(usb=usb, inputs=number(device, "input", 256),
                                  outputs=number(device, "output", 256),
                                  hz=number(device, "srate", 768000)))
    return {"endpoints": endpoints, "other_usb": other_usb}


def audio_inventory(*, mock):
    if mock:
        result = summarize_audio({"SPAudioDataType": [{"_items": [
            {"_name": "Stadia Demo", "coreaudio_device_transport": "coreaudio_device_type_usb",
             "coreaudio_device_input": 1, "coreaudio_device_output": 2, "coreaudio_device_srate": 48000}
        ]}]})
    else:
        if sys.platform != "darwin" or not _lock.acquire(blocking=False):
            raise RuntimeError("unavailable")
        try:
            proc = subprocess.run(["/usr/sbin/system_profiler", "SPAudioDataType", "-json"],
                                  check=True, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                                  stdin=subprocess.DEVNULL, timeout=6)
            result = summarize_audio(json.loads(proc.stdout))
        except (ValueError, TypeError, AttributeError, OSError, subprocess.SubprocessError):
            raise RuntimeError("unavailable") from None
        finally:
            _lock.release()
    return dict(result, mock=mock, installation_allowed=False)
