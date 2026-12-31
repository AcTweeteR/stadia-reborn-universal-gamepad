#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""SUF Studio launcher CLI (127.0.0.1 loopback only, native macOS browser/webview)."""

from __future__ import annotations

import argparse
import asyncio
import os
import socket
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


async def serve_desktop(app: object, parent: int) -> None:
    """Let the OS assign a loopback port and notify the native window once ready."""
    server = uvicorn.Server(uvicorn.Config(app, log_level="warning"))
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
        listener.bind(("127.0.0.1", 0))
        task = asyncio.create_task(server.serve(sockets=[listener]))
        while not server.started and not task.done():
            await asyncio.sleep(0.02)
        if server.started and not task.done():
            print(listener.getsockname()[1], flush=True)
        while not task.done():
            if os.getppid() != parent or parent == 1:
                server.should_exit = True
                break
            await asyncio.sleep(0.5)
        await task


def main(argv: Sequence[str] | None = None) -> int:
    if argv is None:
        argv = sys.argv[1:]
    if argv and argv[0] == "--bridge":
        companion = STUDIO_DIR.parent / "wifi-companion"
        if str(companion) not in sys.path:
            sys.path.insert(0, str(companion))
        import pad_bridge  # noqa: E402

        return int(pad_bridge.main(argv[1:]) or 0)
    if argv and argv[0] == "--cli":
        tools_dir = STUDIO_DIR.parent
        if str(tools_dir) not in sys.path:
            sys.path.insert(0, str(tools_dir))
        from flasher import cli as suf_cli  # noqa: E402

        return int(suf_cli.main(argv[1:]))

    parser = argparse.ArgumentParser(prog="suf-studio", description="SUF Studio All-in-One app (MIT)")
    parser.add_argument("--version", action="version", version="%(prog)s 0.8.0-alpha")
    parser.add_argument("--host", default="127.0.0.1", help="Loopback address to bind (default: 127.0.0.1)")
    parser.add_argument("--port", type=int, default=8765, help="Local HTTP port (default: 8765)")
    parser.add_argument("--mock", action="store_true", help="Start in deterministic offline simulator mode")
    parser.add_argument("--no-browser", action="store_true", help="Do not open a browser/webview window")
    parser.add_argument("--desktop", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args(argv)

    try:
        if not ipaddress.ip_address(args.host).is_loopback:
            print(f"Refusing non-loopback host {args.host!r}; SUF Studio binds strictly to loopback.", file=sys.stderr)
            return 2
    except ValueError as exc:
        print(f"Invalid host {args.host!r}: {exc}", file=sys.stderr)
        return 2

    app = create_app(mock=args.mock)
    if args.desktop:
        asyncio.run(serve_desktop(app, os.getppid()))
        return 0
    url = f"http://{args.host}:{args.port}"
    print(f"SUF Studio listening on {url} (mock={args.mock}, offline=true)")

    if not args.no_browser:
        threading.Thread(target=_open_ui, args=(url,), daemon=True).start()

    uvicorn.run(app, host=args.host, port=args.port, log_level="warning")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
