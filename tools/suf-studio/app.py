#!/usr/bin/env python3
"""SUF Studio launcher CLI (127.0.0.1 loopback only, native macOS browser/webview)."""

from __future__ import annotations

import argparse
import ipaddress
import sys
import threading
import time
import webbrowser
from pathlib import Path
from typing import Sequence

import uvicorn

STUDIO_DIR = Path(__file__).resolve().parent
if str(STUDIO_DIR) not in sys.path:
    sys.path.insert(0, str(STUDIO_DIR))

from server import create_app  # noqa: E402


def _open_ui(url: str) -> None:
    try:
        import webview  # type: ignore

        webview.create_window("SUF Studio", url, width=1240, height=820, min_size=(960, 640))
        webview.start()
    except ImportError:
        time.sleep(0.45)
        webbrowser.open(url)


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="suf-studio", description="SUF Studio local desktop/web app (MIT)")
    parser.add_argument("--host", default="127.0.0.1", help="Loopback address to bind (default: 127.0.0.1)")
    parser.add_argument("--port", type=int, default=8765, help="Local HTTP port (default: 8765)")
    parser.add_argument("--mock", action="store_true", help="Start in deterministic offline simulator mode")
    parser.add_argument("--no-browser", action="store_true", help="Do not open a browser/webview window")
    args = parser.parse_args(argv)

    try:
        if not ipaddress.ip_address(args.host).is_loopback:
            print(f"Refusing non-loopback host {args.host!r}; SUF Studio binds strictly to loopback.", file=sys.stderr)
            return 2
    except ValueError as exc:
        print(f"Invalid host {args.host!r}: {exc}", file=sys.stderr)
        return 2

    app = create_app(mock=args.mock)
    url = f"http://{args.host}:{args.port}"
    print(f"SUF Studio listening on {url} (mock={args.mock}, offline=true)")

    if not args.no_browser:
        threading.Thread(target=_open_ui, args=(url,), daemon=True).start()

    uvicorn.run(app, host=args.host, port=args.port, log_level="warning")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
