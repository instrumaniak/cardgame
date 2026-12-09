#!/usr/bin/env bash
# Build side-by-side comparisons of web and C++ captures.
# Usage: tools/compare/compare.sh
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="$ROOT/build/compare"
DIFF="$OUT/diff"
mkdir -p "$DIFF"

EXPECTED=(01-home 02-board 03-play 04-level2 05-win 06-lose)
WIDTH=540
HEIGHT=960
EXPECTED_SIZE="${WIDTH}x${HEIGHT}"

check_size() {
  local file="$1" size
  size="$(identify -format '%wx%h' "$file" 2>&1 || true)"
  if [ "$size" != "$EXPECTED_SIZE" ]; then
    echo "error: $file is not ${EXPECTED_SIZE} (got ${size})" >&2
    return 1
  fi
}

for name in "${EXPECTED[@]}"; do
  web="$OUT/web/$name.png"
  cpp="$OUT/cpp/$name.png"
  png="$name.png"

  if [ ! -f "$web" ]; then
    echo "error: missing web capture $png; run play_web.js first" >&2
    exit 1
  fi
  if [ ! -f "$cpp" ]; then
    echo "error: missing C++ capture $png; run run_native.sh first" >&2
    exit 1
  fi

  check_size "$web"
  check_size "$cpp"

  convert "$web" "$cpp" +append "$DIFF/side-$png"
  # Difference heat map; `compare` exits 1 when images differ, which is expected.
  compare "$web" "$cpp" "$DIFF/diff-$png" 2>/dev/null || true
  # `compare` prints its metric on stderr; capture it separately.
  rmse="$(compare -metric RMSE "$web" "$cpp" null: 2>&1 || true)"
  ae="$(compare -metric AE "$web" "$cpp" null: 2>&1 || true)"
  echo "$png RMSE: $rmse | differing pixels (AE): $ae"
done

# Self-control: same build captured twice. This is the noise floor that any
# cross-build difference must clear before it means anything.
CONTROL="$OUT/control.txt"
: > "$CONTROL"
for game in web cpp; do
  base="$OUT/$game/01-home.png"
  repeat="$OUT/$game/01-home-repeat.png"
  if [ ! -f "$base" ] || [ ! -f "$repeat" ]; then
    echo "error: missing $game self-control capture" >&2
    exit 1
  fi
  check_size "$base"
  check_size "$repeat"
  rmse="$(compare -metric RMSE "$base" "$repeat" null: 2>&1 || true)"
  ae="$(compare -metric AE "$base" "$repeat" null: 2>&1 || true)"
  printf '%s home self-control RMSE: %s | AE: %s\n' "$game" "$rmse" "$ae" | tee -a "$CONTROL"
done
