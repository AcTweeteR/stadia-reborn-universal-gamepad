# SPDX-License-Identifier: MIT
"""Read-only HID inventory. Never opens a device or changes its mode."""
import datetime
import json
import os
import platform
from pathlib import Path
import sys
import time

from ..flasher.transport import DeviceDetector


def collect(detector):
    samples = []
    for device in detector.enumerate(query_oem=False):
        samples.append({"vid_pid": device.vid_pid, "mode_hint": device.mode,
                        "serial_present": bool(device.serial)})
    return {"utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
            "system": platform.system(), "release": platform.release(),
            "machine": platform.machine(), "simulation": False,
            "interfaces": samples, "identity_verified": False,
            "installation_allowed": False}


def main():
    directory = Path("backups") / "inventory"
    directory.mkdir(mode=0o700, parents=True, exist_ok=True)
    path = directory / f"hid-{time.time_ns()}.json"
    try:
        report = collect(DeviceDetector())
    except Exception as exc:
        print(f"Inventario incompleto ({type(exc).__name__}). Comprueba hidapi y los permisos.", file=sys.stderr)
        return 2
    with os.fdopen(os.open(path, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600), "w") as out:
        json.dump(report, out, indent=2)
    print(path)
    print("Interfaces candidatas", len(report["interfaces"]))
    print("Identidad sin verificar. No instalar.")
    return 0 if report["interfaces"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
