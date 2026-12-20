#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Launch SUF Studio locally on macOS Apple Silicon (no Gatekeeper/driver changes).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOOLS_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

if [[ -x "${TOOLS_DIR}/.venv/bin/python" ]]; then
  PYTHON_BIN="${TOOLS_DIR}/.venv/bin/python"
else
  PYTHON_BIN="$(command -v python3)"
fi

if [[ "$(uname -s)" == "Darwin" && "$(uname -m)" != "arm64" ]]; then
  echo "Warning: running on $(uname -m); SUF Studio is tuned for Apple Silicon (arm64)." >&2
fi

exec "${PYTHON_BIN}" "${SCRIPT_DIR}/app.py" "$@"
