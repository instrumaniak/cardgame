# Plan: Align the C++ edition with the web reference game

## Goal

Make the C++/raylib edition of *Drop the Volunteer* resemble the offline web
reference in gameplay and graphics, and provide a repeatable way for an agent or
developer to play both games, capture screenshots, and compare them.

The web build lives at:

```
../forward-game-offline/
```

Similarity is the target, not a pixel-perfect clone: where the web game relies on
DOM/CSS behavior, we implement the equivalent in idiomatic raylib/C++.

## Decisions

- The comparison harness lives in this repo under `tools/compare/`.
- Visual parity comes first; gameplay parity follows.
- We adapt to raylib/C++ rather than replicate the web DOM exactly.
- All generated screenshots and diffs go to `build/compare/` (gitignored).

## Tooling (verified working, no system installs required)

| Piece | Method |
|---|---|
| Web game | `python3 -m http.server` on `forward-game-offline/` |
| Web automation | Playwright via Node (browsers already cached) |
| Native game | Xvfb virtual display owned by `run_native.sh` |
| Native screenshots | ImageMagick `import -window root`, spawned from Node |
| Native input | `xdotool` (XTEST) via Node `child_process` — no ctypes/FFI |
| Image comparison | ImageMagick `compare`/`convert` (heat map, RMSE, AE) plus agent visual review |

The web viewport is set to 540x960 portrait (T040; was 960x540), which is
exactly the design resolution, so captures compare 1:1. The native run uses
the same Xvfb screen size and `LIBGL_ALWAYS_SOFTWARE=1` for reproducible
Mesa software rendering.

## Findings so far

- Both games begin by dragging a hero card onto a drop zone.
- Home screen differences:
  - Web: logo "Drop the volunteer" + "into the abyss", centered circular drop
    target, one row of four hero cards, hero description line.
  - C++: "VOLUNTEER" title, 4x2 hero grid, and the Start button lands at
    y~680 in a 540-tall design space (off-screen). The harness therefore starts
    a run by dragging a hero onto the drop zone instead of clicking Start.
- Board differences:
  - Web: three columns (inventory / board / map with level dots and location).
  - C++: web-style inverted board with current row at bottom and hero pinned at
    bottom-center; left inventory + hero panel, right map column; level dots;
    location (biome) header. Board cards are 128x168.
- Determinism:
  - C++ uses `std::mt19937`, which default-seeds to 5489; comparison runs set
    `GAME_TEST_SEED=42`, so board content is reproducible run to run.
  - Web uses `Math.random`, which Playwright overrides with a seeded PRNG
    before page load.

## Harness design

```
tools/compare/
├── run.sh              # one-command orchestrator (server + captures + diffs)
├── run_native.sh       # Xvfb wrapper; owns the X server lifetime
├── serve_web.sh        # static server for the web build (Python http.server)
├── play_web.js         # Playwright: seeded RNG, scripted actions, screenshots
├── play_native.js      # xdotool input + ImageMagick captures under Xvfb
├── lib/child.js        # bounded children: timeouts + TERM/KILL process groups
├── compare.sh          # montages + RMSE/AE + diff heat maps
└── README.md           # selectors, coordinates, workflow, safety notes
```

Principles:

- Drive the web game through DOM selectors (`v-droppable` drop zone,
  `.home-hero-wrap`, card rows, map rows), not blind coordinates.
- Drive the native game with real X11 mouse events at virtual coordinates.
- Isolate state per run: fresh browser context (clear localStorage) and a reset
  `save.json` so both games start clean.
- Seed randomness where possible: injected seeded `Math.random` for the web
  game; the C++ RNG is deterministic by default.
- Name captures by game state (`01-home`, `02-board`, `03-play`, ...) so runs
  are comparable across sessions.
- Crash/memory safety: no self-re-exec (Xvfb is started once by a wrapper),
  every child process has a timeout and a SIGTERM→SIGKILL fallback, browsers
  and the game are closed in `finally`, the mouse button is released on exit,
  and the orchestrator reaps its web server on every exit path. The native
  recorder refuses to touch a real display without `COMPARE_XVFB=1`.

## Phases

1. **Harness**
   - Add `tools/compare/` scripts and README.
   - Validate captures of both games at the home and board states.
2. **Baseline play-through**
   - Play both games: home -> level 1 -> later levels -> win/lose.
   - Collect canonical screenshots for each state.
3. **Gap report**
   - Compare layout, spacing, colors, typography, card sizes, HUD elements,
     animations, interactions, and game flow.
   - Prioritize visual gaps, then gameplay gaps.
4. **Visual fixes (C++)**
   - Home screen layout, including the off-screen Start button.
   - Board layout modeled on the web three-column structure where it makes
     sense in raylib.
   - HUD, map, inventory, card sizing and typography.
5. **Gameplay fixes (C++)**
   - Align flow and interactions with the web reference.
6. **Verification**
   - Re-run the harness for side-by-side captures.
   - Run `make test` and keep all tests passing (add tests for new logic).

## Acceptance criteria

- `tools/compare/` can reproduce captures of both games in one command each.
- Side-by-side images exist for every canonical state.
- Visual gaps from the gap report are addressed or explicitly deferred.
- `make` builds without warnings and `make test` passes.

## Risks and notes

- The web bundle is minified; DOM structure is the reliable interface, not
  internal JS modules.
- Without a window manager, Xvfb windows keep their requested size; the harness
  sets the Xvfb screen to the game window size for 1:1 coordinates.
- Animations make frame-exact diffs noisy; compare stable states and use RMSE
  as a trend indicator, not a hard threshold.
- The web game persists progress in localStorage; a fresh context is required
  for repeatable runs.
- The game writes `save.json` into the working directory when heroes are
  unlocked; the harness runs from a scratch directory and resets it.
- Playwright's plain `page.screenshot()` does not disable animations; if
  captures become too noisy, freeze the clock and pass
  `animations: 'disabled'` / a reduced-motion context.

## Execution log

- Harness prototyped in `cardgame-c99` and moved here. (Early Python recorder
  `play_c99.py`/`play_cpp.py`; superseded by `play_native.js`.) Capture output
  lives in `build/compare/cpp/`.
- Board layout updated: `BOARD_ACTIVE_ROW_Y = 184`, hero pinned at
  `(480, 448)`, active-row cards at `(344,268) / (480,268) / (616,268)`,
  board cards 128x168 with 8px gap; board origin 280,184.
- Home drag coordinates: hero `(264, 384)` to drop `(480, 192)`.
- Reworked the native recorder in Node (`play_native.js`) using `xdotool` and a
  shared bounded-child helper (`lib/child.js`). Removed `play_cpp.py`: its
  Xvfb guard checked `COMPARE_NO_XVFB`, which was never set, so every run
  re-exec'd `xvfb-run` recursively and could exhaust PIDs, memory, and X locks.
- Added `run.sh` (single command + server cleanup) and `run_native.sh` (Xvfb
  wrapper); web captures now use `animations: 'disabled'`; `compare.sh` emits
  a heat map and an AE count alongside RMSE.
- C++ baselines have been re-measured with `tools/compare/run.sh`. The gap
  report lives in `specs/game-parity-gap-report.md`.
- Home screen first parity slice: exact web strings, Zepto 32/16 title and
  subtitle, and a 16px hero-grid gap aligned to the web's x=200. Home RMSE
  dropped from 0.1178 to 0.1103 (trend only).
- Web play capture now asserts a real board change; previously it silently
  duplicated the board capture. Web fullscreen hint is hidden via CSS.
- C++ RNG can be pinned with `GAME_TEST_SEED` (set to 42 by `run_native.sh`).
  Board content still differs from web because the generators differ.
- Board three-column/HUD restructure and level/win/lose state hooks are
  deferred; see the gap report's priority order.
- T040 portrait (2026-12-10): viewport/Xvfb changed to 540x960 and the
  first portrait baseline was recorded in the gap report (01-home RMSE
  0.178666/AE 195,476; 02-board 0.370813/510,825; 03-play 0.402485/511,750;
  04-level2 0.377040/510,327; 05-win 0.240126/517,299; 06-lose
  0.241693/517,724). Not comparable to the landscape baselines above.
