#!/usr/bin/env bash
# One-command comparison: serve web, capture both games, build diffs.
# Usage: tools/compare/run.sh
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="$ROOT/build/compare"
PORT="${PORT:-8123}"
URL="http://127.0.0.1:$PORT/index.html"
SERVER_PID=""
CURRENT_PID=""

terminate_current() {
  if [ -n "$CURRENT_PID" ]; then
    kill -TERM "$CURRENT_PID" 2>/dev/null || true
    wait "$CURRENT_PID" 2>/dev/null || true
    CURRENT_PID=""
  fi
}

cleanup() {
  terminate_current
  if [ -n "$SERVER_PID" ]; then
    kill "$SERVER_PID" 2>/dev/null || true
    wait "$SERVER_PID" 2>/dev/null || true
    SERVER_PID=""
  fi
}
trap cleanup EXIT
trap 'cleanup; exit 130' INT
trap 'cleanup; exit 143' TERM

run_step() {
  local pid status
  "$@" &
  pid=$!
  CURRENT_PID=$pid
  if wait "$pid"; then
    status=0
  else
    status=$?
  fi
  CURRENT_PID=""
  return "$status"
}

mkdir -p "$OUT/web" "$OUT/cpp" "$OUT/diff"
rm -f "$OUT"/web/*.png "$OUT"/cpp/*.png "$OUT"/diff/*.png "$OUT/control.txt"

"$ROOT/tools/compare/serve_web.sh" >"$OUT/server.log" 2>&1 &
SERVER_PID=$!

ready=0
for ((i = 0; i < 50; i++)); do
  if curl -fsS "$URL" >/dev/null 2>&1; then
    ready=1
    break
  fi
  if ! kill -0 "$SERVER_PID" 2>/dev/null; then
    echo "error: web server exited during startup (see $OUT/server.log)" >&2
    exit 1
  fi
  sleep 0.1
done
if [ "$ready" -ne 1 ]; then
  echo "error: web server did not start (see $OUT/server.log)" >&2
  exit 1
fi
if ! kill -0 "$SERVER_PID" 2>/dev/null; then
  echo "error: web server is not running (see $OUT/server.log)" >&2
  exit 1
fi
if grep -q "Address already in use" "$OUT/server.log" 2>/dev/null; then
  echo "error: port $PORT already in use (see $OUT/server.log)" >&2
  exit 1
fi

run_step node "$ROOT/tools/compare/play_web.js" --url "$URL"
run_step "$ROOT/tools/compare/run_native.sh"

# State-specific captures use test hooks on both sides rather than long
# scripted play-throughs.
for state in level2 win lose; do
  run_step node "$ROOT/tools/compare/play_web.js" --url "$URL" --state "$state"
  run_step "$ROOT/tools/compare/run_native.sh" --state "$state"
done

run_step "$ROOT/tools/compare/compare.sh"
