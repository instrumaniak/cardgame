# T042: Web map rail parity

## Status: done
## Phase: 6
## Critical: false

## Goal

Replace the T040 portrait map rail (3 row markers aligned to the visible
cards, one dominant-type icon, row numbers, faded dots for past rows)
with the web build's map component, adapted to the 50px portrait rail:

- One equal-height segment per board row, full rail height, row 0 at the
  bottom (web `.box-map` flex column-reverse over all rows).
- Segment line 4px at left+8, `#666355`; gold `#d2b995` for the active
  row and the next two incoming rows; past rows at 25% opacity; 1px dark
  separators between segments (web line border-top/bottom).
- Per-row icons by the web rules (max one each, web order): item (star,
  any item slot), monsters (skull, only when every placed slot is a
  non-boss monster), boss (red skull), biome, place (chest). Consumed
  slots count as empty, matching the web's cleared slots.
- Gold player triangle at the active segment's bottom edge.
- No row numbers (web has none).
- Visibility gating (web): shown only when the player holds the `map`
  item and is in the main location (not in a chest).

Portrait adaptation: the rail is 50px wide where the web column fits all
five icons at 16px; the port draws up to two icons per row at 14px
(generated boards produce at most two icon types per row in practice).

## Depends On

- T038 — web game parity (original map spec)
- T040 — portrait layout (rail position/size kept; marker semantics replaced)
- T041 — card visual parity (same white-box-vs-web method; icons atlas)

## Files

- `src/render/map_draw.{h,cpp}` — segmented full-height rail, web icon
  rules, active/incoming/past styling, player triangle.
- `src/screens/game_screen.cpp` — gate the `drawMap` call on the map
  item + main location.
- `specs/raylib-cpp/03-ui-systems.md` — map rail description update.

## Acceptance Criteria

- [x] Rail shows one segment per board row for the full height, row 0 at
      the bottom; active + next two segments gold, past rows faded to
      25%, future segments grey with dark separators.
- [x] Row icons follow the web rules (full-monster skull, item star,
      red boss skull, biome, chest) in web order; player triangle marks
      the active segment; no row numbers or square ticks.
- [x] Rail hidden without the map item and inside chests; unchanged
      otherwise (no layout/logic changes).
- [x] `make test`, format-check, default + tools builds, and headless
      screenshot comparison against the web map pass.

## Notes

- Implementation tracked here while in flight (2026-12-10).

## Implementation Notes (2026-12-10, completion)

- Icon rules transcribed from the web `mapping` component: item =
  any placed item slot; monsters = every placed slot is a non-boss
  monster (`has_full`); boss = boss-flagged monster; biome/place =
  any placed slot of that type. Icons drawn in web DOM order
  (item, monsters, boss, biome, place), capped at two per row for the
  50px portrait rail (14px icons at +17/+35 offsets fit exactly).
- Incoming gold follows the web class rule exactly
  (`current < id < current + 3`, i.e. active + next two); past rows
  render at 25% alpha including icons; consumed slots count as empty.
- Player triangle is centred on the active segment's bottom edge and
  half-clips at the rail bottom on row 0, matching the web.
- Visibility now matches the web computed property: map item in bag
  AND main location (`!inChest`). Heroes without the map item (e.g.
  warrior) no longer show a rail until one is looted.
- Gantry note: most generated rows mix card types, so the full-monster
  skull is legitimately sparse (web rows behave the same); the staged
  seed-42 rail shows biome (top), red boss skull, chest and star icons.
- Verification (2026-12-10): `make test` 156/4,213 PASS; format-check
  clean; default + tools builds warning-free (also fixed three
  pre-existing `visualSlug` missing-initializer warnings surfaced by
  the tools build); `check-shipping` PASS. Headless Xvfb captures:
  generated seed-42 board (segmented rail, gold active/incoming,
  biome/boss/chest/star icons, triangle), no-map warrior run (rail
  hidden), and a staged run after playing row 0 (past segment faded,
  triangle advanced, two-icon row rendered).
