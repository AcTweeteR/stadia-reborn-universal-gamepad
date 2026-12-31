# SPDX-License-Identifier: MIT
"""Build a portable Windows x64 All-in-One SUF Studio package."""
from __future__ import annotations

from importlib import metadata
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys

from smoke_macos import check_engine

STUDIO = Path(__file__).resolve().parent
PROJECT = STUDIO.parents[1]
NAME = "SUF Studio"


def collect_licenses(destination: Path) -> None:
    destination.mkdir(parents=True, exist_ok=True)
    for dist in metadata.distributions():
        name = dist.metadata["Name"]
        if not name or Path(name).name != name or name in (".", ".."):
            continue
        for entry in dist.files or []:
            if ".dist-info" in str(entry) and any(
                word in entry.name.lower() for word in ("license", "copying", "notice", "copyright")
            ):
                source = Path(dist.locate_file(entry))
                if source.is_file():
                    target = destination / f"{name}-{dist.version}"
                    target.mkdir(exist_ok=True)
                    shutil.copyfile(source, target / entry.name)
    prefix = Path(sys.base_prefix)
    for root in (prefix, *prefix.parents):
        for fname in ("LICENSE.txt", "LICENSE"):
            notice = root / fname
            if notice.is_file():
                shutil.copyfile(notice, destination / "Python-LICENSE.txt")
                return


def _copy_release_firmware(destination: Path) -> None:
    rel = PROJECT / "releases" / "v0.8.0-alpha"
    if not rel.is_dir():
        return
    fw_out = destination / "firmware"
    fw_out.mkdir(exist_ok=True)
    for item in rel.iterdir():
        if item.is_file() and item.suffix in {".bin", ".json", ".txt", ".md"}:
            shutil.copyfile(item, fw_out / item.name)


def main(destination: Path) -> None:
    if platform.system() != "Windows":
        raise SystemExit("Build on Windows x64 with Python 3.13.")
    destination = destination.resolve()
    destination.mkdir(parents=True, exist_ok=False)
    dist = destination / "dist"
    build_env = {**os.environ, "PYINSTALLER_CONFIG_DIR": str(destination / "cache")}
    subprocess.run([
        sys.executable, "-m", "PyInstaller", "--onedir", "--name", NAME, "--noupx",
        "--distpath", str(dist),
        "--workpath", str(destination / "work"), "--specpath", str(destination),
        "--paths", str(STUDIO), "--paths", str(STUDIO.parent),
        "--paths", str(STUDIO.parent / "wifi-companion"),
        "--hidden-import", "server", "--hidden-import", "pad_bridge",
        "--collect-submodules", "uvicorn",
        "--collect-submodules", "usb", "--hidden-import", "hid",
        "--add-data", f"{STUDIO / 'web'};web",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/suf_wifi_guard.py'};wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/stadiacast_proto.py'};wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/cast_wire.py'};wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/pad_bridge.py'};wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/cast_errors.py'};wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/cast_gamepad.py'};wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/cast_inputs.py'};wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/cast_virtual_gamepad.py'};wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/STADIACAST-LICENSE.txt'};wifi-companion",
        str(STUDIO / "app.py"),
    ], env=build_env, check=True)

    bundle = destination / NAME
    (dist / NAME).rename(bundle)
    (bundle / "Start-SUF-Studio-Simulator.bat").write_text(
        '@echo off\r\n"%~dp0SUF Studio.exe" --mock\r\n', encoding="utf-8"
    )
    (bundle / "Start-SUF-Studio-USB.bat").write_text(
        '@echo off\r\n"%~dp0SUF Studio.exe"\r\n', encoding="utf-8"
    )
    shutil.copyfile(PROJECT / "LICENSE", bundle / "LICENSE-SUF.txt")
    shutil.copyfile(STUDIO.parent / "wifi-companion/STADIACAST-LICENSE.txt", bundle / "LICENSE-StadiaCast.txt")
    collect_licenses(bundle / "Third-party licenses")
    _copy_release_firmware(bundle)

    exe = bundle / f"{NAME}.exe"
    for mock in (True, False):
        check_engine(exe, mock)

    shutil.make_archive(str(destination / "SUF-Studio-Windows-x64"), "zip", str(destination), NAME)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: python tools/suf-studio/build_windows.py NEW_OUTPUT_DIR")
    main(Path(sys.argv[1]))
