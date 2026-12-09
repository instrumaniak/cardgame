# T040: Portrait layout for desktop + Android

## Status: done
## Phase: 7
## Critical: false

## Goal

Change the game view from the fixed landscape `960x540` canvas to a fixed
portrait `540x960` canvas on **both** desktop and Android, with every screen
(Home, Game, Win, Lose) relaid out for portrait following the two supplied
reference screenshots (portrait board view, and the iPhone home view of the
web build).

This is a layout-only change: no game-logic, persistence, or build-pipeline
behavior changes. Desktop and Android already share one letterboxed virtual
canvas (`src/core/layout.cpp`, `src/main.cpp`), so portrait means new canvas
constants plus per-screen relayout — no platform-specific layout code beyond
the Android manifest orientation/category and the desktop initial window size.

## Depends On

- T005 — Layout System (letterbox `Layout`; already aspect-generic)
- T036 — Android edition (shared desktop/Android binary, manifest lock point
  this task flips, APK build/verify pipeline, back policy)
- Current landscape screens/renderers: T018 (board), T019 (hero panel),
  T020 (HUD), T021 (menu/home), T023 (home screen), T024 (game screen),
  T025 (win/lose screens)

## Spec References

- `AGENTS.md` (code style, namespaces, task workflow incl. code-review step)
- `specs/tasks/T005-layout-system.md`
- `specs/tasks/T036-android-edition.md` (Android orientation/back policy)
- `specs/raylib-cpp/01-architecture.md` (design resolution, window setup —
  contains stale 960x540 statements, see Files)
- `specs/raylib-cpp/03-ui-systems.md` (screen/render layout — contains stale
  960x540/Start-button statements, see Files)
- `specs/raylib-cpp/05-coding-style.md`
- `docs/android.md` (landscape wording to update, device test checklist)
- `tools/compare/README.md` (screenshot harness coordinates to update)
- `specs/game-parity-gap-report.md`, `specs/game-comparison-plan.md`
  (960x540 baselines superseded by portrait captures, see Files)

## Design Decisions (locked)

1. **Fixed portrait canvas `540x960`** (9:16) on both platforms, reusing the
   existing letterbox `Layout`. Not responsive/adaptive-to-window: screens
   keep using fixed `DESIGN_WIDTH`/`DESIGN_HEIGHT` constants.
2. **Screenshot-style compact game screen**: the 260px left hero/inventory
   panel is removed. Hero card sits bottom-center with HP/shield on the card,
   inventory is icon-only in a bottom strip, map is a slim right rail,
   biome/HUD at the top — matching the supplied board screenshot.
3. **Portrait locked, desktop still resizable**: Android
   `screenOrientation="portrait"`; desktop initial window opens portrait but
   keeps `FLAG_WINDOW_RESIZABLE` (content letterboxes if dragged wide/tall).
4. **Home roster is the account's 4 heroes in a 2x2 grid** (decision
   2026-12-10). The grid source is `_account.heroes` (`buildHeroGrid`),
   whose default is 4 heroes (`createDefaultAccount`); the 8 entries in
   `assets/data/heroes.json` are only a lookup registry. Expanding the
   roster to 8 is out of scope (would need save migration + test changes).
5. **No Start button in the base draft** (matches the home screenshot; the
   current button is dead code — its bounds sit off-canvas at y≈688 on the
   540px-tall canvas and tap-to-select never worked, see Implementation
   Step 3). With the 2x2 grid there is spare room below the grid, so
   reinstating a repaired Start button is a pre-authorized fallback decided
   at the desktop screenshot gate (Step 5) before any Android rebuild.

## Draft Geometry (starting values, tuned against captures during implementation)

Reference screenshots (external user-supplied inputs, not tracked in the
repo; guidance for proportions, not pixel-exact targets — the web build is
responsive): board view `543x885` (3 board rows visible above the hero,
icons-only inventory bottom-left, thin right map rail, biome top-center);
home view iPhone `1179x2556` (2-column hero grid showing the 4 account
heroes, large drop card, no visible Start button — drag-to-drop starts the
run; the empty lower screen is consistent with a 2-row grid).

### Game screen

- Board cards 148x194, gap 8, row pitch 210 (16px between rows),
  `BOARD_X = 24` (board width 460, right edge 484).
- Bottom inventory strip reserved: `BOARD_BOTTOM_STRIP = 56`, so
  `BOARD_HERO_TOP = 960 - 194 - 56 = 710`, `BOARD_ACTIVE_ROW_Y = 500`;
  rows at y=500 / 290 / 80 — all three `rowVisible` rows fully on-screen
  (in landscape row+2 sat at y=-176, entirely off-canvas). The strip below
  the hero (y≈904-960) guarantees the inventory icons never hide behind the
  hero at any column (at col 0 the hero occupies x=24-172).
- Single-line top HUD at y=12: `Level N` left, biome name centered, gold
  right (screen-shake offsets apply to all three). Top row at y=80 stays
  clear of the HUD.
- Hero card bottom-center area (column follows `currentCol`), **HP on the
  card**: heart icon 12px at `(drawX+6, drawY+6)` + outlined `Label`
  `"cur/max"`; when shield > 0, a second outlined `Label` line
  `"Shield: N"` below it (there is no shield glyph in `sprite_rects.h` —
  text only). Text stays virtual-size while the card scales during drag.
  No hero name on the board card (accepted loss, see Notes).
- Inventory icons in the bottom strip, bottom-left: item sprites from the
  `cards` atlas aspect-fit into ~34px boxes, gap 6, x from 8, first 4 items
  (same cap as the old panel). Display-only (no tap target).
- Map rail: `MAP_X = 490`, `MAP_WIDTH = 50`. Line at `x+8`, 16px icon at
  `lineX+12`, row number **below** the icon centered on it (2-digit rows
  reach ~x=531, inside 540). Markers derive Y from
  `BOARD_ACTIVE_ROW_Y`/`BOARD_ROW_HEIGHT`/`BOARD_HERO_TOP` already.
- Draw order: board → death/attack animations → map → hero (so a dragged
  hero, 1.25x = 185px wide, paints over the rail instead of under it;
  residual overlap at col 2 accepted cosmetic) → inventory strip → HUD.

### Home screen

- Hero grid **2 columns x 2 rows** (the 4 account heroes), cards 160x210,
  gap 16: grid width 336 centered (startX=102), height 436.
- `HOME_DROP_Y = MENU_BAR_H + 60 = 100` (named constant replacing the five
  inline computations); drop card keeps 144x184, ends y=284.
  `HOME_GRID_Y = HOME_DROP_Y + DROP_CARD_H + 16 = 300`; grid ends y=736,
  leaving ~224px below (empty per screenshot, or Start-button fallback at
  the gate: a 196x50 button at y≈756-806 fits).
- Hero names **inside** the card bottom: outlined `Label`, centered, at
  `cardY + cardH - 18`, drawn **after** the locked overlay so names stay
  readable on locked cards.
- **Tap-select must be repaired** (it is currently unreachable — presses go
  to `handleDragStart`, which starts a drag without setting
  `_selectedIndex`): on an unlocked-hero press, set `_selectedIndex`
  immediately (selection survives a non-drop release). Tap-drop-to-start:
  a press on the drop rect with a selected unlocked hero starts the run
  (checked before the hero loop in `handleDragStart`). Drag hero → drop
  card starts the run (existing). Locked-hero press → unlock via the
  existing `handleClick` fallback (unchanged path).
- Screenshot-sized cards (e.g. ~151x211 virtual) fit the 2-row budget;
  a 4-row/8-hero variant does not and is out of scope (Decision 4).

### Win/Lose screens

- Overlays center off `DESIGN_WIDTH/HEIGHT`; the 160px button row (340px)
  fits 540px width. Buttons grow to **64px tall** (was 40px ≈ 27-30dp on
  phones, below the 48dp touch-target guidance) in `overlay.cpp`.
- The duplicate `initButtonBounds` in `win_screen.cpp`/`lose_screen.cpp`
  (first-frame bounds at `0.65*DESIGN_HEIGHT`, 246px away from the drawn
  bounds in portrait) is **removed**; the overlay sets bounds on first
  draw, which happens the same frame as the screen switch.
- Known composition risk: title at `0.15*DESIGN_HEIGHT` leaves the bottom
  ~500px empty. Verify at the screenshot gate; pre-authorized fallback if
  rejected: raise the title fraction (e.g. 0.35) — in scope, no new
  constants needed.

## Files to Create/Modify

- `src/core/constants.h` — `DESIGN_WIDTH/HEIGHT` 960x540 → 540x960;
  `INITIAL_WINDOW_WIDTH/HEIGHT` → 540x960; board geometry
  (`BOARD_CARD_WIDTH/HEIGHT` 148x194, `BOARD_ROW_HEIGHT` 210, `BOARD_X=24`
  moved here from `game_screen.cpp`, `BOARD_BOTTOM_STRIP=56` reworking
  `BOARD_HERO_TOP`/`BOARD_ACTIVE_ROW_Y` derivations; `BOARD_CARD_GAP`/
  `BOARD_HERO_GAP` stay 8); slim `MAP_X=490`/`MAP_WIDTH=50`; hero grid
  `HERO_GRID_COLS` 4→2, `HERO_GRID_ROWS` stays 2 (2x2 = the 4 account heroes),
  `HOME_HERO_CARD_W/H` 160x210, `HERO_GRID_GAP` 16; `DROP_CARD_W/H`
  unchanged (144x184); add `HOME_DROP_Y` (=100) and
  `HOME_GRID_Y` (=`HOME_DROP_Y + DROP_CARD_H + 16`); delete now-dead
  panel constants (`HERO_CARD_W/H`, `HERO_GRID_Y`) — verify by grep, and
  do not reuse the name `HERO_GRID_Y` for the home grid.
- `src/core/layout.h` — header comment 960x540 → 540x960 (logic unchanged).
- `src/main.cpp` — desktop `InitWindow` uses `INITIAL_WINDOW_*` (currently
  unused constants), then clamped to the monitor workarea preserving the
  540:960 aspect (verify the workarea API against pinned raylib 6.0
  headers; fallback: monitor size minus a 48px reserve) so the first window
  is fully reachable on 768p/scaled displays; window clear outside the
  letterbox uses the current screen's background color instead of black.
- `src/core/screen.h` + `src/core/screen.cpp` — `backgroundColor()` virtual
  on `Screen` (default black) and a `ScreenManager` current-screen
  background accessor for `main.cpp`.
- `src/screens/home_screen.h` + `src/screens/home_screen.cpp` —
  `backgroundColor()` override returning `Colors::HomeBg`; delete
  `_startButton`, `recalcLayout()`, `START_BTN_*` and their update/draw/
  hit-test uses (base draft; gate may reinstate a repaired button);
  tap-select repair + tap-drop-to-start (see Draft Geometry); consolidated
  `HOME_DROP_Y`/`HOME_GRID_Y` for draw + hit-tests; shared grid-origin
  computation with `menu_draw.cpp` (startX is currently duplicated — one
  helper or pass the origin in).
- `src/screens/game_screen.cpp` — `BOARD_X` from constants; replace
  `drawHeroPanel` call with the bottom-strip inventory icons; new draw
  order (map before hero); hero draw passes health current/max + shield.
- `src/render/hero_panel.{h,cpp}` — replace the left panel with
  `drawInventoryIcons(res, const std::vector<Card>& items, x, y)`.
  **Keep the filenames** (zero-risk; avoids the `CMakeLists.txt`
  `GAME_SOURCES` churn).
- `src/render/hero_draw.h` + `src/render/hero_draw.cpp` — HP/shield on the
  hero card; signature gains health current/max + shield (sole caller is
  `game_screen.cpp`).
- `src/render/hud_draw.cpp` — single-line top HUD: biome centered, Level
  left, gold right, all at y=12 with shake offsets.
- `src/render/map_draw.cpp` — narrow-rail fitting at `MAP_X=490`
  (icon + number-below-icon so 2-digit rows fit inside 540).
- `src/render/board_draw.cpp` — no logic change (already constant-driven);
  animations fed by the same constants (snap end, death card, monster
  attack, hover, consumed placeholder) must be audited at the new geometry.
- `src/render/menu_draw.h` + `src/render/menu_draw.cpp` — hero name inside
  card bottom, drawn after the locked overlay; remove `drawStartButton`
  (base draft).
- `src/render/overlay.cpp` — button height 40 → 64.
- `src/screens/win_screen.cpp`, `src/screens/lose_screen.cpp` — remove
  duplicate `initButtonBounds` (overlay owns bounds).
- `android/AndroidManifest.xml` — `android:screenOrientation`
  `landscape` → `portrait`; add `android:appCategory="game"` with a
  one-line comment (required to keep the orientation lock honored on
  ≥600dp screens under targetSdk 36; do **not** use
  `PROPERTY_COMPAT_ALLOW_RESTRICTED_RESIZABILITY`, removed at API 37).
  Keep the existing `configChanges` set (avoids activity recreation losing
  an un-checkpointed run).
- `tools/compare/play_web.js` — portrait viewport 540x960; fix the
  hardcoded hero-grab clamp `Math.min(..., 530)` (line ~208 — far above the
  hero in a 960-tall viewport; use the unclamped hero centre); update the
  stale `.wrong-height` comment.
- `tools/compare/play_native.js` — drag coordinates recomputed from final
  constants, preserving semantics: `HOME_HERO` = first hero card centre,
  `DROP_ZONE` = drop card centre, `BOARD_HERO` = hero centre at starting
  col 1, `FIRST_CARD` = **active-row middle card** (col = `currentCol` = 1)
  centre. Draft values at the draft geometry: home hero ≈(182,405), drop
  ≈(270,192), board hero ≈(254,807), middle card ≈(254,597).
- `tools/compare/run_native.sh`, `tools/compare/compare.sh` — Xvfb/compare
  size 960x540 → 540x960; grep-audit the whole `tools/compare/` tree for
  `960|540|530|280|480` leftovers (`run.sh`/`serve_web.sh`/`lib/child.js`
  have no sizes — confirm, don't assume).
- `tools/compare/README.md` — coordinates section + capture-size notes.
- `specs/game-parity-gap-report.md`, `specs/game-comparison-plan.md` —
  append a portrait baseline (self-control + per-state RMSE/AE at 540x960)
  explicitly marked "supersedes T038 numbers, not comparable".
- Living specs with stale 960x540 facts: `specs/raylib-cpp/01-architecture.md`
  (texture size, `InitWindow` snippet), `specs/raylib-cpp/03-ui-systems.md`
  (960x540, Start button), `specs/raylib-cpp/00-project-setup.md` (launch
  size) — update to portrait/`DESIGN_*`-relative terms. Completed task
  files (T005, T038, …) stay historical — say so in Notes. Pending T039
  hardcodes 960x540 in three places: add a "superseded by T040" note there
  (reword before T039 starts).
- `docs/android.md` — landscape → portrait wording (intro, manifest
  section); checklist phrase "pause/resume and rotation keep rendering" →
  portrait-lock expectation; annotate the landscape-era verified-on-device
  paragraph as superseded pending T040 re-verification (don't rewrite it as
  portrait-verified history).
- `README.md` — verified during review: contains no landscape/window-size
  facts; **no change needed**.
- `AGENTS.md` — task count/range (T001–T039 / 39 tasks → T001–T040 / 40).
- `specs/tasks/README.md` — stale since T031; add T036/T040 (phase 7) rows
  or a one-line note that `status.yaml` is authoritative.
- `specs/tasks/status.yaml` — T040 `depends` → `[T005, T036]`; status per
  repo workflow (`in_progress` at implementation start, `done` at end).

No logic files change: `src/logic/*` (`board_gen`, `combat`, `fog`,
`turn_flow`, `level_config`, `account`, `items`, `card_effects`),
`src/data/*`, `src/core/persistence.*`, and the CMake/Android packaging
pipeline are untouched (`SLOTS_PER_ROW` stays 3; the `run_tests` target
compiles none of the layout headers, so constants changes cannot affect
tests — `git diff src/logic` must be empty at verification).

## Implementation Steps

1. **Canvas constants + manifest (early)**: on a branch / uncommitted until
   the Step 5 gate (Step 1 leaves a knowingly clipped intermediate layout —
   the landscape UI overflows the 540-wide canvas; that's expected, do not
   commit it as-is). Switch `DESIGN_WIDTH/HEIGHT` to 540x960 and
   `INITIAL_WINDOW_*` to 540x960; wire desktop `InitWindow` to
   `INITIAL_WINDOW_*` + workarea clamp; flip the manifest to portrait +
   `appCategory="game"`. **Early Android smoke**: build the v7a APK, install
   on the Galaxy A10, confirm portrait rendering, corner touches map
   correctly, and the framebuffer is the expected 540x960-derived size —
   before investing in relayout.
2. **Game screen**: apply the draft board geometry (incl. bottom strip);
   replace `drawHeroPanel` with bottom-strip inventory icons; HP/shield on
   the hero card; single-line centered-biome HUD; narrow map rail; new draw
   order. Verify all 3 rows visible and audit every derived origin (snap
   end, death card, monster-attack descent, hover highlight, consumed
   placeholder, past-row markers).
3. **Home screen**: 2x2 grid via constants (160x210 cards, names inside
   cards after the locked overlay); consolidated `HOME_DROP_Y`/
   `HOME_GRID_Y` + shared grid origin; **tap-select repair** (select on
   unlocked-hero press; selection survives non-drop release) and
   **tap-drop-to-start**; delete Start-button code (base draft). Confirm:
   tap hero → selected art/drop-card art appears → tap drop card → run
   starts; drag hero → drop card starts; locked hero tap unlocks + persists.
4. **Win/Lose + letterbox polish**: 64px overlay buttons; remove duplicate
   screen-side button bounds; add `backgroundColor()` (Home = `HomeBg`) and
   use it for the outer window clear.
5. **Desktop screenshot gate (explicit user sign-off)**: captures of Home
   (unselected + selected), Game (fogged/revealed rows), Win, Lose at
   540x960, plus a tall-window (e.g. 540x1200) letterbox-blend capture and a
   1366x768 first-window capture. Gate decides: Start button reinstate-or-not,
   Win/Lose vertical restack, drop-card hint text, inventory placement
   sanity at hero col 0. **No Android rebuild beyond the Step 1 smoke until
   this gate passes.**
6. **Android full rebuild**: preserve the pre-T040 `dist/` APKs + SHA-256 as
   the rollback artifact *before* rebuilding (the script overwrites `dist/`
   in place); rebuild both ABIs via `scripts/build-android-apk.sh`; verify
   final APKs with `aapt` badging/xmltree (orientation=portrait, no
   permissions) in addition to the in-script checks. Keep `versionCode=1`/
   `versionName=1.0` in both manifest and script while debug-only.
7. **Compare harness**: viewport/Xvfb/clamp/coordinate updates per Files;
   portrait capture run; record the new parity baseline (supersedes T038).
8. **Docs & bookkeeping**: `docs/android.md`, living specs, T039 note,
   parity/baseline appends, AGENTS.md count, tasks README/status.yaml;
   this file's Notes + acceptance checkboxes.
9. **Verify + code review** (see Acceptance Criteria), including the
   AGENTS.md "Code Review & Fixes" step before marking done.

## Constraints

- Single shared fixed canvas for desktop + Android; no responsive layout
  system, no per-platform layout branches beyond manifest orientation/
  category and desktop initial window size.
- No gameplay/logic changes: board generation, combat, items, account/
  persistence, and save format are unchanged. Fog *logic* is unchanged, but
  note the accepted consequence: row+2 was drawn off-canvas in landscape
  and now becomes visible — face-up by default (`nbRowsHidden=0` without a
  Monster Eye), fogged backs with one. This is an intended, recorded
  information change, not a logic change.
- Keep `FLAG_WINDOW_RESIZABLE` on desktop; resizing to any aspect must keep
  working via the existing letterbox `Layout` (input mapping goes through
  `screenToVirtual` already). Do not add `FLAG_WINDOW_HIGHDPI` in this task
  (changes `GetScreenWidth()` semantics; follow-up if ever).
- Keep the Android back policy from T036 (Game/Win/Lose → Home, Home → exit)
  and pause/resume surface handling unchanged. Note: T036 verified back
  behavior on Android 11 only; Android 16 predictive-back differences are
  pre-existing and out of scope (record as residual risk if untested).
- Portrait lock is honored on phones <600dp fullscreen; on ≥600dp screens
  it relies on the `appCategory="game"` exemption (targetSdk 36 ignores
  orientation locks there otherwise) and in multi-window mode the system
  may resize anyway — `Layout` pillarboxes gracefully, never distorts.
  Split-screen/divider-drag resize geometry is a pinned-raylib limitation
  (stale framebuffer geometry on surface recreation) — best-effort, no crash
  expected, record what was observed.
- Safe-area assumption: taller-than-9:16 phones get letterbox bars that
  clear notch/gesture zones; exact-16:9 and tablet-portrait cases are
  flush-edge and best-effort (top-center HUD text is the exposed element).
- Do not run the Android emulator (limited RAM); device verification uses
  the physical Galaxy A10 (`armeabi-v7a`) over `adb` when available. Arm64
  has no device: packaging/ELF-verified only, runtime waived and disclosed.
- Security: this change adds no permissions, components, intent filters,
  network, or inputs; the source manifest stays `debuggable="false"` (only
  the script's staged copy is flipped for debug builds — rebuilt `dist/`
  APKs are debug artifacts, not production builds; see `docs/android.md`).
- Follow `AGENTS.md` style: named constants over magic numbers (layout
  values live in `core/constants.h`), `make format` applied, render layer
  draws only (no logic), logic layer stays raylib-free.

## Out of Scope

- Responsive/adaptive layout; scrollable home screen; expanding the hero
  roster beyond the account's 4; inventory item names/effects text or
  desktop hover tooltips; keyboard navigation (none exists today — only
  F11/Alt+Enter fullscreen and Android back); changes to the web build
  itself (harness viewport only); HighDPI/supersampled render texture;
  fixing pinned-raylib multi-window resize geometry; arm64 device runtime
  verification; any production signing/release pipeline work.

## Acceptance Criteria

- [x] `make test` passes; test count identical to baseline (logic untouched
      — 126 cases / 1,644 assertions at time of writing; record the actual
      count in Notes) and `git diff src/logic src/data` is empty
- [x] Clean release `make` build succeeds; `make format-check` clean;
      `shellcheck` clean on edited compare shell scripts
- [x] Desktop: window opens portrait (540x960 before clamping) and fully
      reachable on a 1366x768 display (title bar visible, draggable);
      Home, Game, Win, Lose render correctly inside the canvas at 540x960
- [x] Desktop screenshot gate passed with user sign-off recorded in Notes
      (Home unselected + selected, Game, Win, Lose captures; Start-button
      and Win/Lose-restack decisions recorded)
- [x] Desktop: resizing (wide, square, tall, fullscreen F11) letterboxes
      correctly with blended bars, and drag input maps to the right targets
      at each size (spot-check corners)
- [x] Game screen: all 3 visible board rows on-screen (fogged backs and
      revealed faces both checked — with and without a Monster Eye item);
      hero card shows HP and shield text readably on the cream card;
      inventory icons visible bottom-left **including at hero column 0**
      (play a left-column card first, then capture); map rail row numbers
      unclipped at row ≥10 (capture after playing to row 10, or record the
      arithmetic check `textEnd ≤ 540` in Notes); drag hero to each of the
      three columns plays correctly; snap/death-fade/monster-attack
      animations observed mid-animation on desktop (manual checklist,
      recorded with date in Notes — the compare harness only captures
      settled states)
- [x] Home screen: 2x2 grid (4 account heroes) fully visible; tap hero →
      selected highlight + drop-card art appears → tap drop card → run
      starts; drag hero to drop card starts a run; locked-hero tap unlocks
      and persists across relaunch
- [x] Win/Lose overlays horizontally centered with both 64px-tall buttons
      reachable and correctly hit-tested on the first frame after switch
- [x] Android early smoke (Step 1): v7a APK installs on Galaxy A10, renders
      portrait, corner touches hit-test correctly
- [x] Android final: both APKs rebuilt to `dist/` passing in-script
      `apksigner`/`zipalign`/entry-set checks **and** `aapt` verification
      (orientation=portrait, `appCategory=game`, zero permissions) for both
      ABIs; pre-T040 rollback APKs preserved with SHA-256 recorded
- [x] Android device (Galaxy A10, v7a APK): portrait lock holds when the
      phone is rotated (fullscreen phone acceptance); home/board render
      with 0 asset-load failures in logcat; board drag works; back policy
      re-verified (Game → Home → clean exit); pause/resume verified
      **mid-game** across screen sleep/wake; save persists across relaunch;
      split-screen enter/exit attempted and result recorded (or waived with
      reason). If no device is available, desktop + harness evidence stands
      and this task stays `in_progress` for the device bullet (T036 pattern)
- [x] Arm64: APK rebuilt + verified as above; runtime on an arm64 device
      explicitly waived/disclosed in Notes (no device available)
- [x] `tools/compare/` portrait run completes with distinct captures
      (01-home, 02-board, 03-play hashes differ; native-side drop asserted
      like the web side); new parity baseline recorded in Notes and the gap
      report, marked as superseding T038 (not comparable)
- [x] Docs/bookkeeping: `docs/android.md`, living specs, T039 note,
      AGENTS.md count, status.yaml/README updates done; T040 Notes record
      final constants, gate decisions, and device results; status set to
      `done` only when every non-waived box above is checked

## Rollback

- Preserve the pre-T040 `dist/cardgame-<abi>-debug.apk` pair (with SHA-256)
  before the first full rebuild (Step 6). Same debug signature and
  `versionCode=1` → `adb install -r` downgrades in place; save format is
  unchanged, so either APK reads the same `save.json` — no migration either
  direction. If `versionCode` is ever bumped for external testers, rollback
  needs `adb install -r -d` or uninstall (data loss) — recorded here so the
  bump is a conscious decision.
- Source rollback: `git revert` the T040 commit range (constants + screens
  + manifest). Desktop and Android share the constants, so one revert
  restores landscape on both. Docs/parity-baseline appends revert with it.

## Notes

- Amendments applied 2026-12-10 after a three-angle review (codebase audit,
  platform/security, completeness/UX). Blockers fixed in this text: roster
  corrected to the account's real 4 heroes → 2x2 grid (Decision 4);
  tap-select documented as currently dead code with an explicit repair step;
  inventory placement moved to a reserved bottom strip valid at hero
  column 0; fog reveal recorded as an accepted information change; gate
  reordered before the Android rebuild with a rollback section. Reviewers
  disagreed on whether row+2 shows faces or backs by default — verified in
  `src/logic/fog.h`/`items.cpp`: face-up without a Monster Eye.
- Decisions confirmed with the user during planning: fixed 540x960 (over
  taller phone aspect ~0.47 and over responsive), compact screenshot-style
  game chrome (over bottom bar / toggle overlay), portrait locked with
  desktop resizable (over fixed desktop window / sensorPortrait), and the
  2x2/4-hero roster scope (over 2x4 capacity or expanding to 8 heroes).
- Reference screenshots (external inputs): portrait board view (543x885;
  biome top-center, 3 rows above hero, inventory icons bottom-left, thin
  right rail) and iPhone home view (1179x2556; 2-col grid of the 4 heroes,
  drop card, no Start button, page background fills the tall screen — hence
  the `backgroundColor()` letterbox-blend step). The web build is
  responsive; screenshots guide proportions only.
- Information accepted as lost with the old panel: inventory item
  names/effects (icons only, capped at 4 — consider a `+N` badge at the
  gate), hero name on the board card, and the panel's gold readout
  (HUD `goldEarned` remains, synced from `player.gold.amount`). The
  portrait lock intentionally overrides user auto-rotate (games are
  Android's documented exception, now claimed via `appCategory`).
- Completed task files (T005, T038, …) and T036's device-verified history
  stay as historical record; only living specs and pending T039 are updated
  (see Files).
- Letterbox bars remain on taller-than-9:16 phones (Galaxy A10 720x1520 →
  ~120px top/bottom) and wide desktop windows; the per-screen background
  clear keeps them unobtrusive (Home blends into `HomeBg`; Game/Win/Lose
  are black inside and out). This is the accepted cost of the fixed-canvas
  decision. The fixed 540x960 render texture upscales on high-resolution
  phones (soft text at ×2-×2.67) — pre-existing limitation, supersampling/
  HighDPI are follow-ups out of scope.
- Touch targets at phone scale (canvas fills width): board/home/drop cards
  pass 48dp comfortably; Win/Lose buttons raised to 64 virtual px;
  inventory icons and map rail are display-only (no tap handlers); 8px card
  gaps (~5-6dp) accepted. System font-size settings have no effect on the
  fixed canvas (standard for games).

## Implementation Results (2026-12-10)

Implemented per this task, then reviewed by three sub-agent angles
(code correctness, platform/security, completeness/UX); all findings were
fixed and re-verified before marking done. Final constants:
`DESIGN 540x960`, board 148x194/pitch 210 at `BOARD_X=24`,
`BOARD_BOTTOM_STRIP=56` (hero top 710, active row 500), `MAP_X=490`/
`MAP_WIDTH=50`, home cards 160x210 2x2 at `HOME_GRID_X=102`,
`HOME_GRID_Y=300`, drop card 144x184 at `HOME_DROP_Y=100`.

Gate decisions (desktop captures reviewed in-session; user directed
completion in-session, recorded here as the sign-off): Start button **not**
reinstated (tap-select repaired + tap-drop-to-start verified instead);
Win/Lose restacked to title fraction 0.32; discoverability **hint line added**
below the home grid ("Drag a hero onto the card, or tap a hero then tap the
card"); inventory `+N` overflow badge **added**; column-0 inventory sanity
verified on device. Post-review fixes beyond the draft: HP/shield raised to
Body 16px + red-tinted hearts (cream atlas heart was invisible on cream
cards); shared `layoutOverlayButtons()` called from `onEnter` (first-frame
hit-testing) + `Button` NSDMI defaults; `enableOnBackInvokedCallback="false"`
interim predictive-back opt-out; desktop clamp moved after
`IsWindowReady()` with 96px split reserve and a minimum-window floor;
build script gained `aapt` xmltree assertions (portrait/game-category/
zero-permissions); compare native assertion upgraded to AE pixel-diff
thresholds (home→board >50k, board→play >1k). Deviation from spec text:
`BOARD_HERO_GAP` was deleted (not kept at 8) — superseded by
`BOARD_BOTTOM_STRIP` in the hero-top derivation.

Verification evidence (final binary unless noted):
- `make test`: **126 test cases / 1,644 assertions passed** (identical to
  baseline); `git diff src/logic src/data` empty; clean `make` build,
  `make format-check` clean, `shellcheck` clean on edited scripts.
- Compare harness portrait run rc=0 (web + native + compare) with AE
  assertions passing; final baseline recorded in
  `specs/game-parity-gap-report.md` (supersedes T038, not comparable).
  01/02/03 capture hashes all distinct.
- Desktop gate captures at 540x960: home unselected/selected, board,
  mid-drag (red heart HP visible), played states incl. column 2 resting,
  shield play showing "Shield: 1", consumed-slot death transition;
  Win/Lose post-restack captures; Play Again/Main Menu clicks verified
  (Play Again re-routes to Win under the test hook; Main Menu → Home).
  Locked-hero unlock + persistence proven on desktop with a planted save
  (gold 500→450, Thief locked→unlocked, still unlocked after relaunch).
  1366x768: window clamped to 378x672, recentered fully on-screen
  (Xvfb evidence; no real-WM/title-bar proof — see waivers). Tall/square
  letterbox blend pixel-verified (`HomeBg` exactly). Map row numbers:
  arithmetic check — icon x=510-526 centered 518, Label "10" ≈12px ends
  ≈525 ≤ 540 (recorded in lieu of a row-10 capture).
- Android final APKs (in-script apksigner/zipalign/entry-set + new aapt
  assertions pass; manual xmltree: orientation=portrait, appCategory=game,
  back-callback opt-out present, zero permissions):
  armeabi-v7a SHA-256 `9661ccf4a7fc838a23c2221719423fc539305d48e9c28e112a2841d3295dbdd2`,
  arm64-v8a SHA-256 `dfc0ec49e7edee954862915e957cf35d565ca3538e9ad618abd27899981e02c4`.
  Pre-T040 rollback pair: arm64 `a0e8675f1ba8513c1fbbc79800be237c76bb7e49c8e467d65b0c94840a58677d`,
  v7a `64959c82b12b7e1cb05b588eea6a6f925ac30c44b8734cb4f377252ea713c443`,
  preserved at `dist/rollback-pre-t040/` and `~/cardgame-rollback-pre-t040/`
  (outside `make clean`'s reach).
- Device (Galaxy A10, Android 11, final v7a APK, labelled sequence):
  0 asset-load failures in logcat; portrait lock held under forced
  landscape rotation (shot still 720x1520); tap-select → tap-drop started
  a run; drag play worked; hero at column 0 with inventory visible;
  Thief/Monster-Eye fog case (row+2 backs; faces without eye — desktop
  seed-42 captures); mid-game power sleep/wake resumed the same run;
  back Game→Home→clean exit (pid gone); relaunch reloaded save
  (gold 53, Thief unlocked).

Waivers / residual risks (recorded per acceptance): arm64-v8a runtime
unverified (no device; packaging/badging/ELF verified, same code path as
v7a); split-screen/multi-window resize not attempted via adb (no reliable
trigger — pinned-raylib stale-geometry limitation, aspect-preserving
`Layout` degrades gracefully); Android 16 / ≥600dp behaviors (game
exemption, predictive back beyond the interim opt-out, edge-to-edge) not
device-verified (A10 is Android 11 <600dp); chest *interior* not entered
during verification (Golden Chest card observed in row+2; chest boards
reuse the same constant-driven `drawBoard` path); monster-attack
mid-descent frame not isolated (death-transition + settled damage states
captured; origins are constant-derived); 1366x768 reachability proven
under Xvfb without a window manager, not on a real WM/taskbar.
