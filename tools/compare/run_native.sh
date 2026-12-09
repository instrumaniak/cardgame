#!/usr/bin/env bash
# Capture the native game on an isolated Xvfb display.
# Usage: tools/compare/run_native.sh [--out DIR] [--game PATH] [--state STATE]
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
exec xvfb-run -a -s "-screen 0 540x960x24" \
  env COMPARE_XVFB=1 GAME_TEST_SEED=42 \
  node "$ROOT/tools/compare/play_native.js" "$@"
