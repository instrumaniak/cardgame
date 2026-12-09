# Game comparison harness

Plays the offline web build and the C++/raylib build, captures matching
screenshots, and builds side-by-side comparisons and difference heat maps.

## Requirements

- `node` (Playwright driver, native driver, orchestrator)
- `python3` — only for the static web server (`python3 -m http.server`)
- `curl` — server readiness check in `run.sh`
- Playwright with cached browsers (`npx playwright --version` once)
- `Xvfb` / `xvfb-run`, `xdotool` (XTEST mouse input)
- ImageMagick (`import`, `compare`, `convert`)
- CMake 3.25+ and Ninja (the `make` wrapper delegates to CMake; raylib 6.0,
  nlohmann/json and doctest are fetched pinned by `CMakeLists.txt`)
- `clang-format` on PATH (or the configure step warns and only the
  `format`/`format-check` targets fail; building the game does not need it)
- A built C++ game (`make`)

Native input is injected with `xdotool`,
which uses the same XTEST extension as the former ctypes shim.

## Workflow

From the `cardgame-raylib` repository root:

```bash
make
tools/compare/run.sh
```

`run.sh` serves the web build on 127.0.0.1, captures both games in every
canonical state (home/board/play, level 2, win, lose), stops the server, and
builds the comparisons. It cleans up the server on success, error, Ctrl-C, or
termination.

Individual recorders accept `--state play|level2|win|lose`:

```bash
node tools/compare/play_web.js --url http://127.0.0.1:8123/index.html --state win
tools/compare/run_native.sh --state win
```

Level/end states use test-only hooks: `GAME_TEST_LEVEL` / `GAME_TEST_STATUS`
for C++, and the web build's Vue store (`#app.__vue__.$store`) for web.

The individual steps (useful when debugging one side) are:

```bash
make
tools/compare/serve_web.sh                       # keep running in another terminal
node tools/compare/play_web.js                   # web captures (seeded Math.random)
tools/compare/run_native.sh                      # C++ captures (Xvfb + xdotool)
tools/compare/compare.sh                         # montages, heat maps, metrics
```

## Outputs

```
build/compare/
├── web/           # web captures (01-home.png, 02-board.png, ...)
├── cpp/           # C++ captures, named to match
├── cpp/run/       # scratch working dir (assets symlink, isolated save.json)
├── diff/          # side-<state>.png and diff-<state>.png
├── control.txt    # same-build self-control noise floor
└── server.log
```

All of this lives under `build/`, which is gitignored.

## Coordinates

`play_native.js` drives the game at virtual design coordinates. They are derived
from the C++ layout code:

- Board origin: `BOARD_X = 24`, active row top `BOARD_ACTIVE_ROW_Y = 500`
  (`src/core/constants.h`, portrait 540x960 since T040)
- Board card size: `148x194`, gap `8`, row height `210` (`src/core/constants.h`)
- Hero at starting column 1: hero `(254, 807)`, active-row middle card `(254, 597)`
- Home hero grid (2x2): first card center `(182, 405)`, drop zone center `(270, 192)`
  (hero grid gap is 16px)

If the layout changes, update the constants at the top of `play_native.js`.

## Safety and reliability

- `play_native.js` never re-execs itself. `run_native.sh` starts Xvfb once via
  `xvfb-run`; when the Node process exits for any reason, `xvfb-run`'s EXIT trap
  removes the X server and its auth directory.
- `play_native.js` refuses to run unless `COMPARE_XVFB=1` is set by
  `run_native.sh`, so a stray invocation cannot click on or capture your real
  desktop (your shell may already have `DISPLAY` set to a real session).
- Every external command goes through `tools/compare/lib/child.js`: bounded
  output, a hard timeout, and process-group termination (SIGTERM, then SIGKILL).
  No child can be left running after a timeout.
- The game is spawned detached with stdio ignored and stopped in `finally`.
  If it ignores SIGTERM it is SIGKILLed and reaped, so repeated runs cannot
  accumulate zombies or orphans.
- The mouse button is explicitly released on exit; XTEST button state lives in
  the X server and would otherwise stay held down after a failed drag.
- `play_web.js` closes its browser context and browser in `finally`, so a failed
  selector cannot leak Chromium processes.
- Captures use `animations: 'disabled'` on the web side and a fresh browser
  context with seeded `Math.random` (42). `run_native.sh` sets `GAME_TEST_SEED=42`
  so the C++ RNG is pinned explicitly. The two games still use different
  generation algorithms, so card content differs — see `specs/game-parity-gap-report.md`.
- The web fullscreen hint (`.wrong-height`) is hidden with CSS before capture.
- The web play step asserts that `.board-content` changed after the drag; a
  missed drag fails the run instead of producing a duplicate board capture.

## Notes

- Captures are 1:1: the web viewport is 540x960 (portrait since T040), and
  the C++ window opens at 540x960 (`InitWindow(INITIAL_WINDOW_*)`, equal to
  `DESIGN_*` today; the desktop small-display clamp does not trigger on the
  exactly-sized Xvfb screen) on an equally sized Xvfb screen.
- Portrait captures supersede the T038 landscape baselines in
  `specs/game-parity-gap-report.md` — the numbers are not comparable.
- `LIBGL_ALWAYS_SOFTWARE=1` is set for the native run so Mesa's software
  rasterizer produces reproducible frames under Xvfb.
- `01-home-repeat.png` is captured immediately after `01-home` on both sides;
  `compare.sh` writes `build/compare/control.txt` with the same-build RMSE/AE.
  Cross-build differences must clearly exceed this noise floor.
- RMSE and the differing-pixel count are trend indicators, not pass/fail
  thresholds: font rasterization, anti-aliasing, and in-flight animations make
  cross-stack frame diffs inherently noisy. Review the heat map visually.
- The plan and deeper methodology notes live in `specs/game-comparison-plan.md`.
