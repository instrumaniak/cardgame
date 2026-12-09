#!/usr/bin/env bash
# Serve the offline web build for Playwright.
# Usage: tools/compare/serve_web.sh [web-dir] [port]
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WEB_DIR="${1:-$ROOT/../forward-game-offline}"
PORT="${PORT:-8123}"

if [ ! -f "$WEB_DIR/index.html" ]; then
  echo "error: web build not found at $WEB_DIR" >&2
  exit 1
fi

echo "serving $WEB_DIR at http://127.0.0.1:$PORT"
exec python3 -m http.server "$PORT" --bind 127.0.0.1 --directory "$WEB_DIR"
