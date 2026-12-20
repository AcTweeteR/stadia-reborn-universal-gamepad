# SPDX-License-Identifier: MIT
"""SUF Studio local desktop/web app (MIT, 100% offline)."""

from .server import APP_VERSION, create_app

__all__ = ["APP_VERSION", "create_app"]
