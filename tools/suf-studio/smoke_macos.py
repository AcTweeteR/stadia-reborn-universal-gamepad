# SPDX-License-Identifier: MIT
"""Check the frozen service in both modes without querying any USB devices."""
from __future__ import annotations

import json
import os
from pathlib import Path
import queue
import subprocess
import tempfile
import threading
from urllib.error import HTTPError
from urllib.request import Request, ProxyHandler, build_opener


def _read_port_line(stdout, timeout_s: float = 15.0) -> int:
    q: queue.Queue[str] = queue.Queue(maxsize=1)

    def _reader() -> None:
        try:
            q.put(stdout.readline())
        except Exception:
            q.put("")

    threading.Thread(target=_reader, daemon=True).start()
    try:
        line = q.get(timeout=timeout_s).strip()
    except queue.Empty:
        raise RuntimeError("Engine did not announce a port") from None
    if not line:
        raise RuntimeError("Engine closed stdout before announcing a port")
    return int(line)


def check_engine(engine: Path, mock: bool) -> None:
    with tempfile.TemporaryDirectory() as home:
        env = {**os.environ, "HOME": home, "LOCALAPPDATA": home, "XDG_DATA_HOME": home}
        proc = subprocess.Popen(
            [str(engine), "--desktop", "--no-browser"] + (["--mock"] if mock else []),
            stdout=subprocess.PIPE, text=True, env=env,
        )
        try:
            port = _read_port_line(proc.stdout, timeout_s=15.0)
            client = build_opener(ProxyHandler({}))

            def request(path, data=None, expected=200):
                req = Request(
                    f"http://127.0.0.1:{port}/{path}",
                    data=None if data is None else json.dumps(data).encode(),
                    headers={"Content-Type": "application/json", "X-SUF-Studio": "1"},
                )
                try:
                    with client.open(req, timeout=5) as response:
                        if response.status != expected:
                            raise RuntimeError(f"Unexpected response on {path}")
                        return json.load(response) if path.startswith("api/") else response.read()
                except HTTPError as exc:
                    if exc.code != expected:
                        raise
                    exc.close()

            health = request("api/health")
            if (health["version"] != "0.7.0-alpha" or health["mock_mode"] != mock
                    or health["installation_allowed"] or not health["has_hidapi"]
                    or b"SUF Studio" not in request("")):
                raise RuntimeError("Incorrect version, mode, UI or HIDAPI")
            frame = {"frame_hex": "00 00 66 00 0a 00 00 00 ff ff"}
            if not request("api/wifi-guard/validate-frame", frame)["valid"]:
                raise RuntimeError("Frame parser unavailable")
            if mock:
                usb = request("api/test/stadia-input?mock=true", {})
                if not usb["mock"] or usb["ranges"]["LT"] != [0, 255] or usb["reports"] != 4:
                    raise RuntimeError("HID report simulation failed")
                if (request("api/config?mock=true")["telemetry"]["fw_minor"] != 7
                        or not request("api/devices?mock=true")["devices"]):
                    raise RuntimeError("Simulator unavailable")
            else:
                for route in ("flash", "unlock", "backup", "recover-slot-b"):
                    request("api/" + route, {}, expected=403)
                request("api/config?mock=true", expected=403)
            print("Studio service passed", "simulation" if mock else "diagnostic restrictions")
        finally:
            if proc.poll() is None:
                proc.terminate()
            try:
                proc.wait(timeout=8)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()
                raise
            if proc.stdout:
                proc.stdout.close()
