"""Build a portable macOS arm64 package using the running Python environment."""
from importlib import metadata
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys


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
        notice = root / "LICENSE"
        if notice.is_file():
            shutil.copyfile(notice, destination / "Python-LICENSE")
            return
    raise RuntimeError("Python runtime license was not found")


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
        "--paths", str(STUDIO), "--paths", str(STUDIO.parent), "--hidden-import", "server", "--collect-submodules", "uvicorn",
        "--collect-submodules", "usb", "--hidden-import", "hid",
        "--add-data", f"{STUDIO / 'web'}:web",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/suf_wifi_guard.py'}:wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/stadiacast_proto.py'}:wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/cast_wire.py'}:wifi-companion",
        "--add-data", f"{STUDIO.parent / 'wifi-companion/STADIACAST-LICENSE.txt'}:wifi-companion",
        str(STUDIO / "app.py"),
    ], env=build_env, check=True)
    bundle = dist / NAME
    shutil.copyfile(PROJECT / "LICENSE", bundle / "LICENSE-SUF")
    collect_licenses(bundle / "Third-party licenses")
    for launcher, flag in (("Abrir SUF Studio", ""), ("Simulación SUF Studio", " --mock")):
        path = bundle / (launcher + ".command")
        path.write_text(
            '#!/bin/bash\nset -euo pipefail\ncd -- "$(dirname "$0")"\n'
            f'exec "./{NAME}"{flag} "$@"\n', encoding="utf-8",
        )
        path.chmod(0o755)
    shutil.copyfile(STUDIO / "PORTABLE_ES.md", bundle / "LEEME.md")
    subprocess.run(["/usr/bin/codesign", "--verify", "--strict", str(bundle / NAME)], check=True)
    subprocess.run([
        "/usr/bin/ditto", "-c", "-k", "--keepParent", str(bundle),
        str(destination / "SUF-Studio-macOS-arm64.zip"),
    ], check=True)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: python tools/suf-studio/build_macos.py NEW_OUTPUT_DIR")
    main(Path(sys.argv[1]))
