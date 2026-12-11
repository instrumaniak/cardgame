# Cardgame Lab — debugging & tuning runbook (T039)

Development-only tooling for *Drop the Volunteer*. Everything here is gated
by the CMake option `CARDGAME_DEBUG_TOOLS` (**OFF by default**, fatal error
if enabled for Android). Shipping desktop Release and both Android ABIs
link none of it: debug/sim sources are conditional desktop-only targets,
and the option is rejected at configure time for `ANDROID`.

## Enable the lab

```bash
make sim            # builds tools + runs the Monte Carlo smoke (below)
# or by hand:
cmake --preset debug-tools
cmake --build build-debug-tools --target cardgame balance_sim
./build-debug-tools/cardgame
```

Rollback for any lab surface is simply rebuilding with the option OFF
(reference builds are byte-identical in behavior; see "Shipped-build
delta" below). Refactors that landed with the lab (portable RNG, level
wiring, strict loaders) are behavior-preserving by parity gates.

## In-game inspector (custom HUD, F3)

Phase-0 choice per the T039 Amendment: a zero-dependency raylib HUD in
virtual 540×960 space + JSONL traces first. The pinned ImGui row
(raylib 6.0 + Dear ImGui 1.92.7 `dac0719…` + rlImGui `Raylib_6_0`
`3bc5731…`, 32-bit `ImDrawIdx`, `io.IniFilename=nullptr`) is recorded for
when live widget editing becomes committed scope — it is **not** linked
today, and mixing it with a raylib 6.2 / ImGui 1.93 row would break.

With the lab visible, mouse input over the panel is captured
(`GameScreen::setDebugInputCaptured`) so panel clicks never start a drag.
Keys (desktop only):

| Key | Action |
|---|---|
| F3 | toggle inspector |
| F4 | screenshot of the 540×960 render target (Y-flipped on export) to `build/debug/screenshot-<screen>-f<frame>.png` |
| F6 | reveal fog-hidden rows + game-space debug outlines (slot type colors, legal targets, hover) |
| F7 | dump current run as a scenario (`build/debug/state.json`) |
| F8 | manual reload: strict-validate JSON, replacement-first asset reload, re-enrich only |
| F9 | regenerate current board with seed 42 |

The panel shows busy-frame percentiles (p50/p95/p99/worst over the last
600 frames, measured update+texture-draw only — the 60 FPS wait is
excluded, so targets apply to *busy* time), hero/player/effective stats,
item modifiers, active level config, animation state, the last turn trace
(`CardEffect` incl. shield absorbed/remaining, HP overflow, passive
attack flag), a compact full-board listing (`*` = consumed, `[fog]` =
fog-hidden), and resource load failures / missing lookups.

Enabling the lab never draws RNG: trace summaries are read-only captures
around production `playCard`. A unit test
(`trace capture does not consume RNG`) plus board-fingerprint equality
gates in `test_rng_trace_scenario.cpp` pin this.

## JSONL event trace

`build/debug/trace.jsonl` (override with `CARDGAME_TRACE_FILE`) receives
`run_start` (hero, level, seed, `rng_streams_version`, board fingerprint),
`board_generated`, `card_played`, `card_resolved` (before/after summaries,
effect breakdown, inventory diff, replacement loot for passive kills),
`data_reloaded`/`data_reload_failed`, and `warning` records. Pure logic
only *builds* trace records (`logic/trace.h`); file writing lives in
`src/debug/trace_writer.cpp`, linked only in lab builds. Never commit
`build/` artifacts.

## Deterministic replay & portable RNG

`std::mt19937` raw output is standardized, but
`uniform_int_distribution`/`shuffle` are implementation-defined
(libstdc++ ≠ libc++). All gameplay randomness now goes through
`logic::boundedBelow()` on raw engine output (`src/logic/rng_utils.h`),
with golden-vector tests. Consequence recorded per the Amendment: seed-42
boards changed at this migration point (the old stream was libstdc++-only
anyway, so no cross-platform corpus existed to preserve).

Reproduction triple: `GAME_TEST_SEED` (desktop hooks) + hero + choice
sequence (columns). `balance_sim` records choices per run;
`test_sim_core.cpp` replays a recording through production logic and
requires an identical final board fingerprint (legacy single-stream mode
mirrors `GameScreen::_rng` for parity debugging; split
BOARD/EFFECTS/BOT streams derive from the master seed).

## Scenario core (no editor UI dependency)

`logic::scenario` parses/validates scenario JSON strictly (unknown card
types, bad levels, malformed ops are errors with JSON paths), applies
board operations (`set/clear/consume/replace/addItem/removeItem`) after
generation+enrichment, and serializes back losslessly. `GameScreen`
exposes `debugApplyScenario` (registry-aware items, `allowMultiple`
enforced here), `debugSnapshot/Restore`, `debugInject/Clear/ConsumeCard`,
`debugAdd/RemoveItem`, `debugSetPlayer`, `debugRegenerate`, and
`debugExportScenario` (F7). Schema: `schemas/scenario.schema.json`.
Scenarios never touch the account `save.json`; run them in a temp CWD or
`CARDGAME_TRACE_FILE`-style temp paths when scripting. Import path: set
`CARDGAME_SCENARIO_FILE=/path/to/scenario.json` before launching a lab
build — the scenario is parsed and applied atomically after run init
(any failure restores the pre-apply snapshot and logs diagnostics).
`debugApplyScenario` is rollback-atomic; the pure-logic
`applyScenarioOperations` is not (documented in its header).

Policy rulings implemented with the lab (full list in the T039 file):

- `monster_values` is an ordered int **array** (uniform pick, boss =
  `back()`); legacy objects read as sorted keys with a warning.
  `levels.json` was migrated to arrays matching the former compiled
  table; a parity test compares registry vs compiled configs for all
  6 levels.
- `allowMultiple=false` is enforced in the debug/scenario/sim layer
  (production pickup has no registry access and is unchanged).
- Item `type=drop` (monster-egg) becomes `CardType::Drop`; pickup flow
  treats Item/Drop identically.
- Closest-sprite fallback stays allowed (warning in `check-data`).
- Hero source of truth remains the account save for the 4 playable
  heroes; `heroes.json` is lookup/defaults only.
- Reload policy: re-enrich only, never regenerate; last-good kept on
  failure. Account-save semantics (checked/atomic, never overwrite a
  non-Valid original) are unchanged.
- Chest state (`chestRowsRemaining` still unused) was repaired in T043:
  entering a chest snapshots the main board and the exit card restores
  it (advancing one row); `visitedBiomes` is now appended on biome
  transitions with web group-drain progression — sims and scenarios
  mirror production.
- Intentional behavior change from active-config threading: passive-monster
  replacement loot in chests now comes from the chest config
  (`getChestConfig`, monsterRate 0) instead of the level config, per the
  Amendment prerequisite. Pinned by a dedicated loot test.
- Legacy `monster_values` objects have no single faithful reading (level 4
  stored values, levels 1–3/5/6 stored keys); the sorted-keys shim gets
  5 of 6 historical levels and warns. The shipped file is the canonical
  array form, so production is unaffected.

## Validation gates

```bash
make check-data     # schemas (Draft 2020-12) + semantic checks
make check-assets   # desktop scan vs Android manifest vs ASSETS.md freeze
python3 tools/lab/check_data.py --data-dir tools/lab/fixtures/corrupt  # expect FAIL
```

`check-data` reports 117 sprite refs against the 1689×1479 atlas and warns
(not fails) on monster values relying on the closest-sprite fallback.
Pinned gate deps: `tools/lab/requirements.txt`
(`check-jsonschema==0.40.0`, `jsonschema==4.26.0`); the scripts fall back
to semantic-only checks when `jsonschema` is absent. In-game, strict
no-throw loaders (`loadFromJsonStrict`) validate into temporaries and
swap only on success — malformed registry JSON is now surfaced as
diagnostics in `AllRegistries::diagnostics` and logged at screen enter,
instead of the old silent `catch (...) {}`.

Asset tracking/licence (prerequisite resolved): binary assets are
tracked in plain git; `ASSETS.md` is the sha256 freeze regenerated
with `check_assets.py --freeze`; `NOTICE` carries the licence inventory.
Fonts are tracked OFL statics (T047): the two subsetted Alegreya TTFs
plus their `OFL-Alegreya.txt` licence text in `assets/fonts/` are committed to
git, and `check-assets` fails if any of them is untracked, if a stray
file appears in that directory, or if a `FntKeys` value does not
resolve to a tracked font in both manifests. (The previous pixel
fonts PearSoda/Zepto were removed in T047 for licence reasons; the
`.gitignore` contents rule still ignores any other file dropped into
`assets/fonts/`.) Any new
img/font file must also be added to the Android manifest arrays in
`src/core/resource.cpp` or `check-assets` (and APK packaging) will fail.
Audio is exempt from the freeze (T046): the eight SFX are synthesized
code (`src/logic/sfx_synth.cpp`), gated by `test_sfx_synth.cpp`
(durations, peak ceilings, RMS targets, determinism) instead of
`ASSETS.md`, and ear-tuned via the lab-only WAV dump —
`GAME_TEST_SFX_DUMP_DIR=<dir>` on a lab build writes the eight WAVs
and logs total synth time (see `docs/audio.md`).

Asset packer note: there is no source-art tree in this repo, so packing
stays deferred by design (validator-first). If source art appears, use
the pinned `reybits/texture-packer` v1.6.0 behind a project adapter
preserving the numeric-rect schema; TexturePacker is local-only optional
and must never become a build dependency.

## Hot reload (polling)

Manual F8 first, then main-thread polling (~250 ms): mtime+size, then
content hash, stable across two polls, applied at a frame boundary
before `screens.update`. Watched paths resolve through `assetPath()`
(same mapping as the loaders) and the directory listing is snapshotted
at startup — files created after launch require a restart. Lab outputs
(`build/debug/...`) are CWD-relative: run from the repo root. JSON goes through the strict whole-set reload
(keep last-good); PNG/TTF go through replacement-first
`ResourceManager::reload*` (load+validate new, swap, unload old; a failed
reload keeps the last-good resource and records a diagnostic). Audio is
never file-watched (T046): F8/manual reload re-synthesizes each sound by
stem via `reloadSound`. Desktop only; Android has no watcher.

## Profiling

Busy-time first, Tracy second (Amendment order):

```bash
cmake --preset profile        # RelWithDebInfo + -fno-omit-frame-pointer + lab
cmake --build build-profile --target cardgame
# F3 busy percentiles / perf baseline:
perf record -g ./build-profile/cardgame   # then perf report / flamegraph
```

Busy-time starting targets on a fixed documented scenario (seed 42,
headless-knight, level 1, 540×960): p95 < 12 ms, p99 < 16 ms (busy =
update+draw-submit, excluding the 60 FPS `WaitTime` saturation and
excluding lab overhead such as screenshots/reloads, which are timed
outside the busy window). Recorded baseline 2026-12-10 (Xvfb, lab HUD):
p50 1.24 ms, p95 2.38 ms, p99 2.91 ms — comfortably inside targets.
Tracy is an opt-in spike: `-DCARDGAME_TRACY=ON` (with lab tools on)
fetches the hash-pinned Tracy 0.15.0 tarball, sets `TRACY_ON_DEMAND` +
`TRACY_ONLY_LOCALHOST`, and enables coarse zones via
`src/debug/profile_zones.h` (`src/main.cpp` frame/update/draw). Client
and server versions must match (protocol 83). Never enable for Android
shipping builds.

Sanitizers (separate preset, never combined with Tracy):

```bash
make sanitize   # ASan+UBSan -O1 -g over run_tests (flags precede FetchContent)
```

As-found baseline (recorded 2026-12-10, `balance_sim` 500 runs greedy):
win rate 0 for all bots — levels 5–6 are currently unreachable in
production generation (`getAvailableBiomes` is empty above level 3 and
only level 6 places an End card), and ~56% of greedy runs end in a
no-legal-move stall. The sim surfaces this faithfully; fixing progression
is a gameplay change outside T039 scope.

## Monte Carlo balance sim

```bash
make sim   # 500 greedy + 500 random runs, paired report
./build-debug-tools/balance_sim --runs 2000 --seed-start 1000000 \
    --hero warrior --bot cautious --out build/debug/holdout.jsonl
./build-debug-tools/balance_sim --runs 500 --set monster_rate=140 \
    --set cards_per_row_2=40 --out build/debug/sweep.jsonl
python3 tools/lab/report_sim.py build/debug/sim-greedy.jsonl \
    --compare build/debug/sim-random.jsonl
python3 tools/lab/report_sim.py build/debug/sim-greedy.jsonl --plot build/debug/sim.png
```

Methodology (per Amendment): bespoke C++ sim driving production logic
(no re-modelled rules); trial-resolve bot scoring on cloned state. The
current row is never fogged in production rendering, so scoring the
played card by identity is information-set legal; when Monster Eye fogs
the row below, trial scoring suppresses that passive slot so its
identity/damage cannot leak. Known limitation: trial clones share the
paired stochastic draw (ruby proc / loot roll), so greedy bots are
clairvoyant about proc outcomes — treat win/loss mechanics as
diagnostics, not human-plausible play;
primary metric predeclared as **win rate** with Wilson CIs; per-level
at-risk denominators; paired-seed A/B deltas with paired-bootstrap CIs
(deterministic seed 42). Holdout seeds use offset `1000000` (recorded in
every header alongside `rng_streams_version` and overrides).

## Shipped-build delta

Tools OFF (default): the entire lab API surface — `GameScreen::debug*`
definitions, scenario/trace sources, and resource reload/key APIs — is
compiled only under `CARDGAME_DEBUG_TOOLS` for the desktop `cardgame`
target, and the option fatally rejects Android configures. Guard with
`make check-shipping` (fails on lab symbols/strings in the default
desktop binary or either Android `libmain.so` that exists). Deliberately
shipped, parity-gated refactors: portable RNG mapping, registry-wired
level configs with the active config threaded into `spawnLoot` (incl.
the chest-loot change noted above), strict loaders that keep last-good
data and surface diagnostics, resource *failure records* (read-only
diagnostics, no reload code), enriched `CardEffect` combat fields, and
the migrated `levels.json` array form. Note `make test` always builds
the pure-logic sim core (`run_tests` is independent of the tools flag;
it links no raylib), and `make profile` builds only `cardgame` while
`make sanitize` builds+runs only `run_tests` — build `balance_sim` via
the `debug-tools` preset when needed.
