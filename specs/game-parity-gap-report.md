# Web ↔ C++ parity gap report

## Method

Captures are produced by `tools/compare/run.sh` at 960×540 with seeded
randomness on both sides (`Math.random` = 42 on web, `GAME_TEST_SEED=42` on
C++). Canonical states: `01-home`, `02-board`, `03-play`, `04-level2`,
`05-win`, `06-lose` (plus `01-home-repeat` self-control). Side-by-side images
and heat maps land in `build/compare/diff/`.

Metrics are **trend indicators only**. The two games generate cards with
different algorithms (web LCG vs C++ `mt19937`), so card identities and values
will never match frame-for-frame. Compare layout, sizing, typography, color,
and flow; use the heat map to find structural gaps. A before/after self-control
baseline is still needed before treating any RMSE change as meaningful.

Latest run (after the first home-screen fixes):

| State | RMSE | Differing pixels (AE) |
|---|---|---|
| 01-home | 0.1103 | 124,892 |
| 02-board | 0.3656 | 517,168 |
| 03-play | 0.3600 | 515,122 |

Board/play are dominated by different card content; home is the meaningful
comparison right now.

## Home screen — partially aligned

Web reference measurements from the shipped CSS:
logo `.logo` 32px Zepto gold, subtitle `.home-sub-title` 16px Zepto,
`.home-drop` 144×184 at x=408, hero wrappers 128×168 with 8px margins
(16px effective gap), single row of four.

Already fixed in C++:
- Title/subtitle strings changed to the exact web text
  ("Drop the volunteer" / "into the abyss").
- Home title font changed from PearSoda 32 to Zepto 32; subtitle to Zepto 16.
- Hero grid gap changed 12 → 16, aligning hero cards to x=200.
- Harness hero drop coordinate updated to (264, 384).

Remaining gaps (deferred, low priority):
- Logo baseline is a few pixels lower than web; the subtitle can overlap the
  drop card at some pulse phases.
- C++ shows two hero rows from the eight-hero account; web shows four heroes.
  Only the first row is visible at 540px, so the visible result matches.
- C++ keeps an off-screen Start button; web has no button. No visible effect.

## Game board — largest gap, deferred

- Web uses three columns: inventory (left), a vertically scrolling board of
  3-card rows (center), and a map column with level dots/location (right).
- C++ uses a compact 3×3 grid at (280, 80) with a hero panel on the left and
  the entire right third unused (black).
- Card size differs: web 128×168 per card; C++ 80×112.
- Web HUD shows level title, location, and inventory item names/effects; C++
  shows a compact hero panel (portrait, HP bar, gold, item icons).
- Decision: restructure toward the web's three-column layout is the next
  visual slice, but it is a large change touching rendering and input. It is
  explicitly deferred from this pass.
- Resolved: empty board slots used to render as purple "0" Monster cards and
  monsters had no sprite because their biome slug was missing. `isEmptySlot()`
  plus biome-aware `enrichBoard()` now show real monster art and blank unused
  slots (see T038 notes).

## Play state

- Previously the web capture was identical to the board capture: the scripted
  drag targeted `.row.visible.on-top` (the upper visible row) and never
  changed state. Fixed by targeting the middle card of the bottom visible row
  and asserting `.board-content` changed before capturing.
- Web `board` vs `play` now differ by 154,190 pixels; C++ by 75,173 pixels,
  confirming both captures represent a played card.

## Flow states (captured with test-only hooks)

- `04-level2`, `05-win`, and `06-lose` are captured on both sides. C++
  uses `GAME_TEST_LEVEL` / `GAME_TEST_STATUS`; web injects state through the
  Vue store. Remaining differences in these states are visual parity gaps
  (typography, background, numeric content), not missing coverage.

## Priority order

1. Board three-column layout, card sizing, and HUD (largest visual gap).
2. Test-only state hooks for level 2+, win, and lose captures.
3. Self-control baseline and masked/structural diffs for meaningful metrics.
4. Minor home typography/spacing polish listed above.

## Acceptance status

- [x] Harness reproduces captures of both games in one command.
- [x] Side-by-side images exist for home, board, and play.
- [x] Home-screen gaps from this report are addressed or explicitly deferred.
- [x] `make` builds cleanly and `make test` passes (123 cases / 1593 assertions).
- [ ] Board/gameplay gaps addressed (deferred to the next slice).
