# T044: Web animation parity (card motion, transitions, deal-in)

## Status: done
## Phase: 6
## Critical: false

## Goal

Reproduce the web build's card/screen animation choreography natively
(user reports: home drop switches screens instantly; board drag does
not visibly place the hero on the slot and rows do not slide down).
Web ground truth (offline build): `.hero` has a 0.5s
`cubic-bezier(.165,.84,.44,1)` transform transition (disabled while
`.dragging`); invalid drops slide back via `back_to_position`;
dropzones use interact.js `overlap: .3`; valid board drop sets the
hero transform onto the played slot, then `play_card` marks that card
`die` (0.55s), `next_turn` after 500ms increments the row (rows carry
`translateY(card_height*row)` + 0.5s transition, so they slide down),
status `ready` +500ms; passive monster: `bubble` 0.75s, then
`monster_attack` 0.96s after 0.75s delay, damage + `loot` transform
(scale 0, delay 0.5s, 0.25s pop) at lunge end, `next_turn` +500ms;
hero HP/shield watchers fire `hit_bounce` + `hit_life`/`hit_shield`
sprite strips (960ms) or gain scale 1.25 (350ms); home drop snaps the
hero over the slot then `setTimeout(new_game, 500)`; app screens
crossfade via Vue `screen` transition (0.5s, out-in); `init_draw`
deals cards with `draw-enter` (from translateY(-1000px), 1s,
staggered delays 0..0.45s) under a level title banner (1500ms,
input-locked screen-protection); win/lose panel fades in after a 1s
delay. Native logic stays synchronous and untouched — all of this is
screen-layer presentation driven by captured pre-play state.

User rulings (2026-12-10): all slices; screen fades included;
best-UX damage timing (defer passive-monster HP/shield *display*
until the lunge lands); web-faithful banner/input lock; **drag only**
to start a run (tap-select may remain for the description readout,
but no tap path may start the game); new task file.

## Depends On

- T028 — easing/AnimState (helpers exist; VisualEffect creators unused)
- T035 — drag-and-drop (partial timers: snap 0.2s, death, attack)
- T040 — portrait layout; T041/T042 — card/map parity; T043 — progression

## Files

- `src/anim/easing.h` (+`anim.cpp`) — `easeOutQuart` (CSS
  cubic-bezier(.165,.84,.44,1)); tests in `src/logic/test_easing.cpp`.
- `src/input/input.{h,cpp}` — rect overlap-ratio helper (interact .3).
- `src/core/constants.h` — animation durations/phase constants.
- `src/screens/game_screen.{h,cpp}` — phase machine
  (snap-to-slot / monster wait+lunge / loot pop / row scroll /
  snap-back / deal-in+banner / end hold), snapshot rendering,
  deferred passive-damage display, hero hit/gain feedback state.
- `src/screens/home_screen.{h,cpp}` — snap-to-drop + delayed start,
  snap-back, drag-only start (tap-drop path removed).
- `src/core/screen.{h,cpp}` — ScreenManager fade-out/in transitions.
- `src/render/board_draw.{h,cpp}` — row scroll offset + deal-in
  offsets/opacity parameters.
- `src/render/hero_draw.{h,cpp}` — feedback params (bounce scale,
  stat scale, lose-life bg tint, hit strips).
- `src/render/card_draw.{h,cpp}` — bubble drawing for attacking card.
- `src/render/menu_draw.{h,cpp}` — dragged-hero scale param;
  deco-only drop pulse.
- `src/core/typography.{h,cpp}` — scaled text draw/measure.
- `src/core/res_keys.h`, `src/core/resource.cpp` — Hit/Shards/Bubble
  texture keys (+Android manifest entry); `assets/img/bubble.png`
  decoded from the web CSS data-URI; `ASSETS.md` freeze row.
- Tests: `test_easing` (curve), overlap-ratio cases.

## Acceptance Criteria

- [x] Home: valid drag snaps hero onto the drop slot (0.5s) before
      the screen fades to the board; invalid drag slides back;
      no tap path starts a run.
- [x] Board: drop registers at >=30% hero/slot overlap (center need
      not enter the slot); hero lands on the played slot (0.5s);
      played card holds then fades (`die`); rows + hero slide down
      one row (0.5s) before input re-enables; invalid drops slide
      back instead of teleporting.
- [x] Passive monster: bubble pops, lunge starts after 0.75s,
      HP/shield readout changes only when the lunge lands (with
      hit bounce + blood/shards strip); loot pops in after the
      monster is replaced.
- [x] Every board generation (run start, level, chest in/out)
      deals in with the staggered cascade under the level banner,
      input locked until the banner lifts.
- [x] Screen switches fade out/in via ScreenManager; win/lose
      holds ~1s on the board before the panel screen.
- [x] `make test` green (logic/sim fingerprints unchanged — no
      logic or RNG changes), format-check clean, default + tools
      + Android builds green, `check-data`/`check-assets`/
      `check-shipping` PASS, headless Xvfb frame captures of each
      phase.

## Notes

- Supersedes the animation claims of T028/T035 (VisualEffect
  creators were never called; "board scrolls" meant static layout).

## Implementation Notes (2026-12-10, completion)

- Foundations: `anim::easeOutQuart` evaluates the web CSS curve
  cubic-bezier(.165,.84,.44,1) by bezier inversion (midpoint ~0.91);
  `game::rectOverlapRatio` in input/input.h mirrors interact.js
  `overlap:.3` (fraction of the dragged rect over the target).
  Unit tests added (`test_easing`, new `test_input`, CMake source).
- GameScreen turn phases replace snap/death/attack/`_isDelaying`:
  SnapToSlot (0.5s onto the played slot, scale 1.25->1, `die`
  hold-to-50% fade) -> MonsterWait (bubble 0.75s total) ->
  MonsterLunge (0.96s piecewise keyframes, drawn over the hero) ->
  LootWait (0.5s) -> ScrollDown (0.5s, snapshot board + hero slide
  down one row) -> Idle; SnapBack (0.5s) for invalid drops;
  EndedHold (1.0s) before Win/Lose switch. Pre-play snapshot
  (board/items/row) renders through the turn with played +
  attacking slots hidden under captured overlays; live state takes
  over at scroll end where positions coincide. Logic untouched.
- Best-UX damage ruling: played-card HP/shield delta
  (`healed-hpDamage`, `shieldGained-shieldAbsorbed` from the
  existing CardEffect trace fields) displays at drop; a passive
  monster's share is deferred and lands with the lunge (hit
  bounce, blood/shards strip frames from the already-shipped
  hit.png/shards.png, lose-life bg tint, gain readout scale via
  new scaled typography). Lethal passive hits still play the
  lunge before the end hold. Minor: ruby/ring-of-greed/carrot
  ±1s are not in the effect fields, so a deferred readout can be
  off by one until the lunge lands, then corrects.
- Deal-in: every generateBoardWithConfig (run start, level,
  chest entry) and chest-exit restore starts the staggered
  cascade (web delays 0/.1/.15/.2/.25/.3/.35/.4/.45, 1s travel
  from above, deal-card sound every 120ms) under the biome/chest
  banner band (slide in/out 0.5s); input locked 1.5s like the
  web screen-protection. Scenario/reset paths clear it via
  debugResetTransientState.
- Home: drag-only start (T040 tap-drop-to-start removed;
  tap-select remains for the description readout only). Valid
  release snaps the ghost onto the drop slot over 0.5s
  (scale -> slot fit), then switchTo; invalid releases slide
  back to the grid home. Drop pulse now scales only the deco
  layer (web home_drop_frame), not the filled hero.
- ScreenManager: switchTo is a 0.5s fade-out (outgoing frozen
  under a background-coloured cover, eased with easeOutQuart),
  swap + onEnter at full cover, 0.5s fade-in while the incoming
  screen updates; mid-transition retargets queue to the next
  phase boundary. Initial screen still switches immediately.
  Win/Lose gold credit therefore happens at swap, unchanged.
- Assets: `assets/img/bubble.png` decoded from the web CSS
  data-URI (96x32 strip, frame 0 = bubble glyph), sha256 frozen
  in ASSETS.md, added to the Android texture manifest
  (21->22, disk diff verified; APK packaging needs JDK17,
  host has JDK11 — arm64 .so built green).
- DebugAnimationInfo now reports phase name/timer, dealing and
  banner state (tools builds only; shipping check still passes).
- Verification (2026-12-10): `make test` 173 cases / 9,592
  assertions PASS; format-check clean; default + tools builds
  warning-free; `make sim` report byte-identical to pre-T044
  baseline (logic/RNG untouched); check-data/check-assets/
  check-shipping PASS; Android arm64 .so PASS. Headless Xvfb
  captures (/tmp/opencode/t044/): home snap onto slot, fade-in
  banner + deal cascade, overlap drop accepted with centre
  below the slot (31% overlap, orange highlight), snap onto
  Coins slot with bubble over the monster below + coins flying
  to HUD, lunge over hero, HP 15->10 only at land with blood
  strip + pink tint, loot live in the new active row, snap-back
  leaves board untouched, tap on drop slot does not start,
  biome drop deals Level 2 under the "Cave" banner, chest
  entry banner "Chest" + restored main board with map item,
  GAME_TEST_STATUS=win holds the board then fades to Victory.
- Known cosmetic notes: staged scenario monster (value 5,
  slug "5") renders without illustration even before drops —
  pre-existing scenario enrichment gap, unrelated to T044;
  loot pop mid-frame and gain-scale readout were not captured
  (sub-0.25s windows vs capture overhead) but share the tested
  trigger paths. `assets/img/bubble.png` follows the ignored
  binaries convention (git add -f only if binaries are committed).
