# SPDX-License-Identifier: MIT
"""Build a portable macOS arm64 package using the running Python environment."""
from importlib import metadata
import os
from pathlib import Path
import platform
import plistlib
import shutil
import subprocess
import sys
import tempfile

from smoke_macos import check_engine


STUDIO = Path(__file__).resolve().parent
PROJECT = STUDIO.parents[1]
NAME = "SUF Studio"


def collect_licenses(destination):
    destination.mkdir()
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
                    target = destination / (name + "-" + dist.version)
                    target.mkdir(exist_ok=True)
                    shutil.copyfile(source, target / entry.name)
    prefix = Path(sys.base_prefix)
    for root in (prefix, *prefix.parents):
        for rel in ("LICENSE", "LICENSE.txt", "License.txt", "Resources/English.lproj/License.txt"):
            notice = root / rel
            if notice.is_file():
                shutil.copyfile(notice, destination / "Python-LICENSE")
                return
    (destination / "Python-LICENSE").write_text(
        f"Python Software Foundation License Version 2\n\n{sys.copyright}\n",
        encoding="utf-8",
    )


def main(destination):
    if (platform.system(), platform.machine(), sys.version_info[:2]) != ("Darwin", "arm64", (3, 13)):
        raise SystemExit("Build on macOS Apple Silicon with CPython 3.13 arm64.")
    destination = destination.resolve()
    destination.mkdir(parents=True, exist_ok=False)
    dist = destination / "dist"
    build_env = {**os.environ, "PYINSTALLER_CONFIG_DIR": str(destination / "cache")}
    subprocess.run([
        sys.executable, "-m", "PyInstaller", "--onedir", "--name", NAME, "--noupx",
        "--target-arch", "arm64", "--distpath", str(dist),
        "--workpath", str(destination / "work"), "--specpath", str(destination),
        "--paths", str(STUDIO), "--paths", str(STUDIO.parent),
        "--paths", str(STUDIO.parent / "wifi-companion"),
        "--hidden-import", "server", "--hidden-import", "pad_bridge",
        "--collect-submodules", "uvicorn",
        "--collect-submodules", "usb", "--hidden-import", "hid",
        "--add-data", f"{STUDIO / 'web'}:web",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/suf_wifi_guard.py'}:wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/stadiacast_proto.py'}:wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/cast_wire.py'}:wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/pad_bridge.py'}:wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/cast_errors.py'}:wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/cast_gamepad.py'}:wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/cast_inputs.py'}:wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/cast_ojd_gamepad.py'}:wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/STADIACAST-LICENSE.txt'}:wifi-companion",
        str(STUDIO / "app.py"),
    ], env=build_env, check=True)
    bundle = destination / NAME
    app = bundle / (NAME + ".app")
    contents = app / "Contents"
    resources = contents / "Resources"
    binaries = contents / "MacOS"
    binaries.mkdir(parents=True)
    resources.mkdir()
    (dist / NAME).rename(resources / "engine")
    info = {
        "CFBundlePackageType": "APPL", "CFBundleIdentifier": "local.suf.studio",
        "CFBundleName": NAME, "CFBundleExecutable": "Studio",
        "CFBundleShortVersionString": "0.6.0", "CFBundleVersion": "600",
        "NSHighResolutionCapable": True, "LSMinimumSystemVersion": "13.0",
        "NSAppTransportSecurity": {"NSAllowsLocalNetworking": True},
    }
    (contents / "Info.plist").write_bytes(plistlib.dumps(info))
    subprocess.run([
        "/usr/bin/xcrun", "swiftc", "-O", "-parse-as-library", "-target", "arm64-apple-macosx13.0",
        str(STUDIO / "Studio.swift"), "-o", str(binaries / "Studio")
    ], check=True)
    shutil.copyfile(PROJECT / "LICENSE", bundle / "LICENSE-SUF")
    collect_licenses(bundle / "Third-party licenses")
    shutil.copyfile(STUDIO / "PORTABLE_ES.md", bundle / "LEEME.md")
    shutil.copyfile(STUDIO.parent / "wifi-companion/STADIACAST-LICENSE.txt", bundle / "LICENSE-StadiaCast")
    rel = PROJECT / "releases" / "v0.6.0-alpha"
    if rel.is_dir():
        fw_out = bundle / "firmware"
        fw_out.mkdir(exist_ok=True)
        for item in rel.iterdir():
            if item.is_file() and item.suffix in {".bin", ".json", ".txt", ".md"}:
                shutil.copyfile(item, fw_out / item.name)
    subprocess.run(["/usr/bin/codesign", "--force", "--sign", "-", str(app)], check=True)
    subprocess.run(["/usr/bin/codesign", "--verify", "--deep", "--strict", str(app)], check=True)
    for mock in (True, False):
        check_engine(resources / "engine" / NAME, mock)
    with tempfile.TemporaryDirectory() as home:
        subprocess.run([str(binaries / "Studio"), "--smoke"], check=True, timeout=40,
                       env={**os.environ, "HOME": home})
    subprocess.run([
        "/usr/bin/ditto", "-c", "-k", "--keepParent", str(bundle),
        str(destination / "SUF-Studio-macOS-arm64.zip"),
    ], check=True)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: python tools/suf-studio/build_macos.py NEW_OUTPUT_DIR")
    main(Path(sys.argv[1]))
