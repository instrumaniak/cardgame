# T043: Playable to the end (no softlocks, reachable End card)

## Status: done
## Phase: 6
## Critical: false

## Goal

Fix board-generation and progression defects that softlock a run or make
completion impossible (user report: active row with a single card at
column 0 while the hero stands at column 2 — no legal move; "make sure
the game can be played to the end"). All rules below are transcribed
from the web build's `init_draw` / `next_level` / `enter_place` /
`leave_place` logic, which the port diverged from:

1. **Sparse rows (the screenshot):** web `nb_cards_by_row` patterns are
   position-fixed for reachability — 1-card rows are always the centre
   slot, 2-card rows are one of {0,1}, {0,2}, {1,2}. Every row is thus
   reachable from any hero column (drop validity is otherwise the same
   `|slot-col| <= 1` rule in both builds). The port shuffled positions,
   so a 1-card row could land at an edge opposite the hero: softlock.
2. **Biome progression:** web tracks `biomes.done` (initial biome sampled
   from the level-1 group and recorded; the chosen biome card recorded
   on transition) and offers, on the last row, the not-done biomes of
   the lowest group that still has any (groups are levels 1/2/3 in the
   biome data, *not* the game level): 3 remaining -> slots 0,1,2;
   2 -> slots 0,2; 1 -> slot 1. The port keyed choices off the game
   level (empty from level 4), never recorded visited biomes, and
   ignored the chosen slug — levels 5-6 (and the End card) unreachable.
3. **Chests never exit:** web `leave_place` restores the main board and
   advances one row. The port's `inChest` was sticky, the main board was
   overwritten on entry, and the biome exit card incremented the level
   and regenerated a fresh chest board forever. Port now snapshots the
   main board on entry and restores it on exit.
4. **Generic item cards:** web resolves board item cards to a random
   registry item at generation. The port left slug `"item"`/empty, so
   playing one added a blank card to the inventory (visible as empty
   inventory boxes). `enrichBoard` now resolves generic item slugs via
   a deterministic board hash (idempotent across re-enrichment).
5. **Level-transition bonuses:** web `next_level` heals +10 per apple
   and +5 shield per ring of protection; the port helpers existed and
   were tested but never called. Now applied in `playCard`.
6. **Generation counts:** places/items pre-seeded once per main board
   (web `nb_places`/`nb_items` = 1 at every level; port scaled by
   level), chest rows seeded from the chest config only (no places,
   items, or boss inside chests), golden-chest card rates corrected to
   web data {10,15,75}.

## Depends On

- T038 — web game parity (original generation spec)
- T039 — Cardgame Lab (sim/scenario tooling used to verify completability)
- T041/T042 — card/map web parity (same white-box-vs-web method)

## Files

- `src/logic/board_gen.{h,cpp}` — new `generateBoard` signature
  (biome slug + exit choices + inChest); web sparse-row patterns;
  main-only places/items/boss; last-row biome placement by choice
  count; chest back-card at centre.
- `src/logic/level_config.{h,cpp}` — `biomeGroup`,
  `nextLevelBiomeChoices(visited, rng)`, `ensureInitialBiome`;
  `getAvailableBiomes` removed; golden-chest rates fixed.
- `src/core/entities.h` — `GameState` gains the saved main-board
  snapshot fields used across a chest visit.
- `src/logic/turn_flow.cpp` — biome transition records visited biome,
  sets current biome, applies apple/ring bonuses; place snapshots the
  main board; biome-in-chest restores it and advances via `nextTurn`
  (fallback: regenerate main board when no snapshot exists, e.g.
  scenario-imported chest states).
- `src/data/game_data.{h,cpp}` — `ItemRegistry::slugForHash`;
  `enrichBoard` resolves generic item slugs deterministically.
- `src/screens/game_screen.cpp` — board generation wiring (initial
  biome, exit choices); active-config refresh after chest exit.
- `src/tools/sim_core.cpp` — same generation wiring; active-config
  refresh after chest exit.
- Tests: `test_board_gen`, `test_level_config`, `test_turn_flow`,
  `test_sim_core`, `test_rng_trace_scenario`, `test_game_data`.
- Specs: `09-level-progression` biome selection + golden rates;
  `docs/cardgame-lab.md` dead-state note updated.

## Acceptance Criteria

- [x] Every generated row (all levels, chest boards included) is
      reachable from any hero column; 1-card rows are centre-only.
- [x] A full run can progress level 1 -> 6 and play the End card:
      biome groups drain in order, visited biomes never re-offered,
      chosen biome becomes the next board's biome.
- [x] Entering a chest and playing its exit card returns to the main
      board on the following row with the chest entry consumed.
- [x] Board item cards resolve to real registry items (name/sprite/
      effects) in game, sim, and scenario paths.
- [x] `make test`, format-check, default + tools builds, `make sim`
      (no empty-legal-move stalls; level 6 reachable), `check-data`,
      and headless play-through screenshots pass.

## Notes

- Board RNG streams change (new draw patterns); seed-42 boards differ
  from T041 captures. No logic resolution changes beyond the named
  web rules; layout and hit-testing untouched.

## Implementation Notes (2026-12-10, completion)

- Sparse-row softlock (user screenshot: hero col 2, only card at col 0):
  port shuffled sparse positions; web fixes 1-card rows to the centre
  and 2-card rows to {0,1}/{0,2}/{1,2}. Generation now follows the web
  patterns exactly (pre-seeded place/item slots only add reachability),
  proven by a property test over all levels/seeds/chest boards: every
  row has a placed card within drop range of every column.
- Progression: `visitedBiomes` is now recorded (initial biome sampled
  from group 1 at run start; chosen biome recorded on transition and
  adopted as `currentBiome`), and last-row choices come from
  `nextLevelBiomeChoices` (lowest non-drained group, shuffled):
  levels 1->6 drain group1 (4) -> abyss -> underworld -> End. The old
  `getAvailableBiomes(level, ...)` (empty from level 4) is removed.
- Chests: entry snapshots the main board into `GameState.savedBoard`;
  the exit biome card restores it and advances one row via `nextTurn`
  (web `leave_place`). Scenario-imported chest states without a
  snapshot fall back to regenerating the main board. Chest boards use
  web generation (no seeded places/items/boss; sparse middle row for
  golden chests; centre back-card exit). Active loot config is
  refreshed on exit in both GameScreen and the sim.
- Items: `enrichBoard` resolves generic item slugs ("" / "item") to a
  deterministic registry item via a board-content hash +
  `ItemRegistry::slugForHash` — idempotent across re-enrichment, works
  in game/sim/scenario/debug paths with no extra RNG draws. (Previously
  board item cards added a blank slug to the inventory.)
- Bonuses: apple (+10 HP) and ring of protection (+5 shield each) now
  actually apply on biome transitions (helpers existed but were never
  called). Golden-chest cards/row corrected to web {10,15,75};
  chest/item seeding is once per main board (web nb_places/nb_items=1)
  with inclusive rows 0..r-3. Seed boards differ from T041 captures.
- Verification (2026-12-10): `make test` 166 cases / 9,473 assertions
  PASS (new reachability property, progression drain, chest round-trip,
  item-resolution coverage); format-check clean; default + tools builds
  warning-free; `check-data`/`check-shipping` PASS; Android arm64 PASS.
  Sim: `make sim` stalls 0/500 (was ~26-56%); 14,000-run sweeps across
  heroes show 0 stalls, levels 5-6 reached, and outright wins exist
  (thief 3/2000, harpy 3/2000, headless-knight 5/5000) — the End card is
  reachable and winnable end-to-end. Difficulty spike at level 4->5
  (~8-11% of level-4 reachers advance) matches the web data tables
  (level-4 monster values 9-11); balance unchanged.
- Headless Xvfb play-through: staged chest entry shows real resolved
  chest items (Monster Egg / Map / Monster Skull), exit card centre,
  and the main board restored at the following row with the rail back.
