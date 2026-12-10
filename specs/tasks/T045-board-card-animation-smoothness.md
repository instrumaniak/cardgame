# T045: Board card animation smoothness (scroll sync, row fades)

## Status: done
## Phase: 6
## Critical: false

## Goal

Fix board-row scrolling desync reported after T044 ("hero card once
dropped on the row doesn't scroll with all other cards towards the
bottom; need more smooth appearance & disappearance of the cards").
Web ground truth: rows carry `translateY(cardHeight * current.row)`
with a 0.5s transform+opacity transition. On `next_turn` the row
index commits instantly, so every row element transitions down one
card height from its current position; the played row loses
`.visible` (opacity -> 0 over the same 0.5s), the new top row gains
it (opacity -> 1), and fog (`hidden` class) flips at the commit
moment. The hero simultaneously transitions back to rest
(`back_to_position`), same duration/curve, staying locked over the
played row as both slide down. Cards themselves only animate on
mount (`draw-enter`), on play (`die`), on monster attack, and on
loot transform — no per-turn card animation in web.

Root cause (native): T044's `rowScrollOffset()` returned
`-ROW_HEIGHT * (1 - ease(t))`, i.e. the snapshot board teleported
up one row at scroll start, slid back to its snap positions, then
teleported down again at the live-board swap — while the hero
slid down smoothly throughout. Correct snapshot equivalent:
offset `0 -> +ROW_HEIGHT * ease(t)`, ending exactly where the
live board positions are (seamless swap), hero using the same
easing/distance so the pair stays locked.

## Depends On

- T044 — phase machine + snapshot rendering (this corrects its
  scroll offset sign and adds the missing row fades)

## Files

- `src/screens/game_screen.cpp` — `rowScrollOffset` sign;
  pass scroll progress to `drawBoard`.
- `src/render/board_draw.{h,cpp}` — scroll-progress parameter:
  outgoing row fades out, entering row (currentRow+3) included
  and fades in, fog evaluated against the incoming row during
  scroll, deal-in row fade (web row opacity transition on mount).

## Acceptance Criteria

- [x] No teleport at scroll start or at the live swap: rows move
      monotonically down one row height, hero locked over the
      played slot for the whole slide.
- [x] Played row fades out during the scroll; entering top row
      fades in; fog flips at scroll start, not at swap.
- [x] Deal-in rows fade in over 0.5s under the card cascade.
- [x] `make test`, format-check, default + tools builds green;
      headless captures of scroll start/mid/end show continuous
      motion (normal + monster turns).

## Notes

- Fog crossfade (face/back blend) deliberately not added: web
  swaps front/back instantly at commit (`display:none/block`);
  flipping at scroll start matches that timing.

## Implementation Notes (2026-12-10, completion)

- Root cause confirmed in code: T044 `rowScrollOffset()` returned
  `-ROW_HEIGHT * (1 - ease(t))` (0 at scroll end, -210 at scroll
  start) while the preceding phases render the snapshot at offset
  0 — board teleported up one row at scroll start, slid back to
  its snap positions, then teleported down at the live swap; the
  hero (correct +210 slide) therefore never matched the cards.
- Fix: offset is now `+ROW_HEIGHT * easeOutQuart(t)` (0 -> +210):
  snapshot rows slide down from their snap positions and end
  pixel-identical to the live board (seamless swap); hero uses
  the same ease/distance in heroDisplayCenter, staying locked
  over the played slot for the whole slide (mirrors web
  `back_to_position` + row translateY transitions).
- Appearance/disappearance (web .row opacity transition):
  drawBoard takes scrollProgress — during ScrollDown the
  outgoing (played) row fades 1->0, the entering row
  (currentRow+3, now included in visibility) fades 0->1, and fog
  is evaluated against the incoming row from scroll start
  (web commit timing) instead of flipping at the swap. Deal-in
  rows additionally fade in over 0.5s (web row opacity on mount)
  under the per-card cascade. Loot overlay rides the same
  offset, so it slides in with its row.
- Verification (2026-12-10): make test 173 cases PASS;
  format-check clean; default + tools + Android arm64 builds
  PASS; check-shipping PASS; sim report identical to baseline.
  Xvfb captures (/tmp/opencode/t044/scroll1, plain1, monster1):
  scroll-start (hero on slot, rows unmoved), scroll-mid (hero
  locked over the fading played row, entering row faded in at
  top), scroll-end == idle (no swap pop), monster turn final
  state unchanged (loot in active row), deal-in rows dimmed by
  the row fade under the banner.
