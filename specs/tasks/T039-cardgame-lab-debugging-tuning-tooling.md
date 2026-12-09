# T039: Cardgame Lab debugging tuning tooling

## Status: pending
## Phase: 6

> **Resolution note (T040, 2026-12-10):** the design resolution changed from
> 960x540 landscape to 540x960 portrait. The three "960×540" mentions in this
> file (design-resolution bullet, ImGui letterboxing note, raw render target)
> are superseded — reword them to `DESIGN_WIDTH`/`DESIGN_HEIGHT`-relative
> terms before T039 implementation starts. No other T039 content is affected.

## Goal

Research and plan development-only tooling for debugging, inspection, tuning, reproduction,
visualization, profiling, level/scenario editing, and reproducible asset pipelines for
*Drop the Volunteer*. Build a **Cardgame Lab**: a Dear ImGui + `rlImGui` in-game inspector;
custom generated-board scenario editor; deterministic replay; event tracing; validated JSON;
hot reload; Tracy profiling; real-time plots; and headless Monte Carlo balance testing.

This task records research and a proposed implementation plan. It does **not** mean the tools
have been implemented.

## Depends On

- T030 — Final Polish
- T038 — Web Game Parity
- Existing pure logic tests and `tools/compare/` screenshot harness
- Preserve all pre-existing working-tree changes; do not overwrite or clean user work

## Spec References

- `AGENTS.md`
- `specs/game/00-overview.md`
- `specs/game/01-board-generation.md`
- `specs/game/02-card-types.md`
- `specs/game/03-item-effects.md`
- `specs/game/04-combat-system.md`
- `specs/game/05-healing-shields.md`
- `specs/game/06-gold-scoring.md`
- `specs/game/08-fog-visibility.md`
- `specs/game/09-level-progression.md`
- `specs/game/10-ui-screens.md`
- `specs/raylib-cpp/01-architecture.md`
- `specs/raylib-cpp/02-gameplay-systems.md`
- `specs/raylib-cpp/03-ui-systems.md`
- `specs/raylib-cpp/04-build-test.md`
- `specs/raylib-cpp/05-coding-style.md`
- `specs/game-comparison-plan.md`
- `specs/game-parity-gap-report.md`
- `tools/compare/README.md`

## Files to Create/Modify

### Proposed development-only modules

```text
src/debug/debug_overlay.*
src/debug/debug_state.*       // snapshots, event records, trace output
src/debug/scenario.*          // scenario parsing, validation, serialization
src/render/debug_draw.*       // optional game-space rendering
src/tools/balance_sim.cpp     // optional headless simulator; no Raylib
schemas/                      // JSON schemas
tools/asset_pipeline/         // pack + validate + regenerate
```

### Proposed integration points

- `src/main.cpp` — optional `GAME_DEBUG_TOOLS`; render developer panels after game render target;
  route input safely; keep shipping builds clean
- `src/screens/game_screen.*` — expose explicit snapshot/inspection/mutation APIs; no render-layer mutation
- `src/logic/*` — optional event trace output without changing gameplay or RNG draws
- `src/data/game_data.*` — report malformed/missing data; validated atomic reload; expose registry state
- `src/core/resource.*` — report missing/invalid assets; reload changed resources safely; diagnostics
- `Makefile` — proposed `GAME_DEBUG_TOOLS`, `make check-data`, `make check-assets`, `make profile`,
  `make sanitize`, and separate asset targets; keep normal `make`, `make debug`, `make test`, `make format`
- `assets/data/*.json` — eventually data-driven, schema-validated tuning data
- `assets-src/` / `art/` — originals, separate from generated runtime outputs
- `build/debug/` — logs, screenshots, replay, profiler output; do not commit generated artifacts

### External research candidates, not current dependencies

- Dear ImGui + `rlImGui`
- ImPlot
- Tracy
- `perf` + FlameGraph
- RenderDoc
- Tiled / LDtk (only if boards become authored tilemaps)
- TexturePacker CLI / free-tex-packer
- Aseprite CLI (only if Aseprite is used)

---

# Research findings

## Verified current repo facts

- **C++17 + Raylib 6.0**; vendored `vendor/raylib/raylib.h` reports `RAYLIB_VERSION "6.0"`.
- Fixed **960×540** design resolution rendered to an offscreen `RenderTexture`, then letterboxed:
  - `src/core/constants.h`
  - `src/core/layout.cpp`
  - `src/main.cpp`
- Fixed target FPS: `TARGET_FPS = 60`, approximately **16.67 ms/frame**.
- Screens: home, game, win, lose.
- **Procedurally generated 15-row × 3-column boards**, six main levels.
- `generateBoard()` places chests, items, normal shield/heal/gold/monster cards, injected boss,
  biome cards, or end card; then `data::enrichBoard()` adds names, descriptions, and art.
- `LevelConfig` fields:
  - `rows`
  - `cardsPerRow[3]` — relative weights for selecting **1, 2, or 3 cards per generated row**,
    not a literal per-row card count
  - `monsterRate`, `shieldRate`, `healRate`, `goldRate`, `itemRate`
  - `monsterValues`
- Board-generation details:
  - first row has no monsters
  - second-to-last row has `Cards::Boss` in center when `monsterValues` is nonempty
  - boss value is `monsterValues.back()`
  - last row has biome cards or `Cards::End`
  - level 6 is hardcoded for end-card and `hasEndCard`
  - chest count `1 + (level - 1) / 2`
  - injected item count `1 + (level - 1) / 2`
  - `CardType::Place`, `CardType::Item`, `CardType::Biome`, `CardType::EndCard`,
    `CardType::Monster`, `CardType::Shield`, `CardType::Heal`, `CardType::Gold`
  - `Cards::Chest`, `Cards::GoldenChest`, `Cards::Item`, `Cards::Boss`, `Cards::End`
  - normal shield/heal/gold values currently use random integer 1–9
  - `pickCardValue` for monsters samples `config.monsterValues`
- `GameState` contains hero slug; HP/shield/gold/inventory; `athelasUsed`; board; status;
  current level/row/col; `goldEarned`; `visitedBiomes`; `currentBiome`; `inChest`;
  `chestRowsRemaining`; `chestType`; `VisualEffect`s.
- `CardSlot` contains `Card`, `revealed`, `consumed`, `placed`.
- `isEmptySlot()` checks only `placed`, not zero card contents.
- `CardSlot::revealed` currently appears less important than `consumed`, `placed`, fog, and rendered
  reveal state; verify before relying on it.
- Current fog/rendering:
  - `rowVisible(row,currentRow)` returns current + next two rows
  - `rowFog` depends on `getNbRowsHidden(items)`
  - `drawBoard()` draws only `placed`, non-empty slots; consumed slots draw a placeholder
  - hidden cards are shown as card backs only if `rowVisible` and `rowFog`; otherwise not drawn
- `CardEffect` currently reports:
  - `damage`, `healed`, `goldEarned`, `shieldGained`, `message`, `soundEffect`, `monsterAttacked`
- `CombatResult` currently reports:
  - `damageToPlayer`, `shieldAbsorbed`, `playerShieldRemaining`, `dodged`, `goldGained`
- `resolveMonster()` does not propagate all `CombatResult` details into `CardEffect`.
- `GameScreen` has drag/snap/death/monster-attack animation:
  - `_dragging`, `_dragOffset`, `_dragPosition`, `_hoveredCol`, `_hoverValid`
  - `_snapping`, `_snapStart`, `_snapEnd`, `_snapTimer`, `SNAP_DURATION = 0.2`
  - `_cardDying`, `_dyingRow`, `_dyingCol`, `_dyingCard`, `_deathTimer`, `DEATH_DURATION = 0.55`
  - `_monsterAttacking`, `_attackingRow`, `_attackingCol`, `_attackingCard`, `_attackTimer`
  - `ATTACK_DURATION = 0.96`, `ATTACK_DELAY = 0.75`
  - `_isDelaying`, `_delayTimer`
- Valid drop currently requires:
  - `GameStatus::Ready`
  - non-empty, not consumed slot
  - target in current row
  - `abs(col - currentCol) <= 1`
- `GameScreen::MAX_LEVEL = 6`
- Card rendering:
  - `CardType::Monster` → purple frame
  - `CardType::Heal` → red frame
  - `CardType::Shield` → gray frame
  - `CardType::Gold` → yellow frame
  - `CardType::Item`, `CardType::Drop`, `CardType::Biome` → hero frame
  - `CardType::Place` → chest frame
  - `CardType::EndCard` → light frame
  - sprite is drawn if `spriteW > 0`, `spriteH > 0`, atlas `cards` exists
  - sprite fitting uses `margin = 8`, preserves aspect ratio, centers sprite
  - name and numeric value are rendered for placed/revealed cards
- Art:
  - `assets/img/cards.png`, packed atlas
  - current read-only check: **117 sprite references**, all in atlas bounds
  - current atlas size: **1689×1479**
  - separate frame overlays, `card-back`, `icons`, hero-frame, etc.
  - sprite source rectangle fields are `spriteX`, `spriteY`, `spriteW`, `spriteH`
  - some shield/heal/gold values share rectangles; current value-to-art data relies on exact entries
  - read-only check found no missing starting-item references in current `heroes.json`
- Resources:
  - `ResourceManager` loads top-level `assets/img/*.png`, `assets/audio/*.mp3`, `assets/fonts/*.ttf`
  - keys are filename stems; no path-preserving keying
  - no current checking of `LoadTexture`, `LoadSound`, `LoadFont` returned validity
  - `tex()`, `snd()`, `fnt()` assert keys exist but cannot detect invalid loaded content
  - `hasTex()`, `hasSnd()`, `hasFnt()` check key presence only
  - no hot reload; no watcher; no reload API
  - rendering receives `const ResourceManager&`
- JSON:
  - `nlohmann::json`
  - `CardRegistry`, `ItemRegistry`, `HeroRegistry`, `LevelRegistry`, `BiomeRegistry`
  - `cards.json`, `items.json`, `heroes.json`, `levels.json`, `biomes.json`
  - `CardRegistry::loadFromJson` loads `monsters`, `shields`, `heals`, `golds`
  - `CardRegistry::getCard` / `getMonster` return generated fallbacks
  - `CardRegistry::getMonster` borrows closest available sprite if value has no exact art; generated
    name/description attempt integer replacement
  - `ItemRegistry::getItem` returns a minimal fallback card if slug is unknown
  - `HeroRegistry::getHero` returns a minimal locked fallback hero if slug is unknown
  - **Malformed JSON / I/O failure is silently ignored**; `readFile()` returns empty string
  - registry loaders use `catch (...) {}` or return on empty; fields usually default
  - JSON `items.allow_multiple` is loaded as `ItemEntry::allowMultiple` but not used
  - JSON item `type=drop` is not currently used by `ItemRegistry::getItem()`, which returns `CardType::Item`
  - current `items.json` has `monster-egg`, `omelette`, and other item slugs; `monster-egg` can appear as
    `CardType::Drop` through other logic; `checkMonsterEggCombo()` can create `omelette`
- **Level JSON is currently not wired to main level generation.**
  - `GameScreen::generateBoard()` calls `logic::getLevelConfig(level)`, not `_regs.levels`
  - `checkMonsterPlay()` calls `getLevelConfig(gameState.currentLevel)`
  - `getLevelConfig()` uses a hardcoded `configs[6]`
  - `getChestConfig(chestType, level)` is hardcoded
  - `getAvailableBiomes()` uses hardcoded per-level biomes and excludes visited biomes
  - `LevelRegistry` reads `nb_cards_by_row`, `monster_values`, `rows`, rates but outputs `LevelData`
  - current `assets/data/levels.json` values match compiled `getLevelConfig()`, but editing JSON is not
    sufficient to change generated levels
  - `_regs.levels` currently has no production reads
- **Hero construction is duplicated.**
  - `heroes.json` has slug, name, description, `life_max`, shield, cost, locked, starting items, sprite
  - `HeroRegistry` reads those fields
  - `HomeScreen::buildHeroGrid()` builds `Hero` from `save.json`, not directly from `heroRegistry`
  - `HomeScreen::buildHeroGrid()` uses saved `lifeMax`, shield, bag, cost; hero data supplies name,
    description, sprite, and slug
  - `logic::createDefaultAccount()` hardcodes four heroes and starting items matching initial JSON
  - `GameScreen::initGameState()` uses `_hero.lifeMax`, `_hero.shield`, `_hero.startingItems`
  - `_hero.startingItems` comes from `save.bag`, not directly from `heroes.json`
  - existing `save.json` can override source-art/hero JSON changes; migration must be explicit
- **Item effects are hardcoded.**
  Examples:
  - monster-skull +1 monster damage per copy
  - raw-meat +1 heal; rotten-meat −1 heal
  - shiny-shield +1 shield; rusty-shield −1 shield
  - omelette +3 max HP per copy; ring-of-vitality +5 max HP
  - cursed-shield max HP 1; shields become additive
  - apple +10 HP on level change (some runtime helpers may not currently be called)
  - ring-of-protection +5 shield on level change (some runtime helpers may not currently be called)
  - ring-of-courage +5 shield when life == 1
  - emerald +4 gold per copy per monster
  - amethyst doubles a gold card then removes itself
  - invisibility-cloak dodges passive monster attacks when HP is even
  - athelas saves death once
  - dragon-wing affects shield for a fight
  - monster-eye affects hidden rows
  - carrot +1 HP when changing column
  - horn +20 heal spawn rate
  - scales +20 shield spawn rate
  - fossil +10 monster spawn rate
  - `spawnLoot()` uses current `LevelConfig`, inventory items, RNG; it does not include item loot
  - `getLevelConfig()` used for loot in current `checkMonsterPlay()`
- **Some helpers are tested but not called in production.**
  Verified no production call sites for `applyAppleEffect`, `applyRingOfProtection`, `applyAmethyst`,
  `applyCursedShield`, or `applyDragonWing`, in addition to verifying which helpers *are* called.
  Current production uses `applyAthelas`, `checkMonsterEggCombo`, `calcMaxHp`,
  `hasItem`, `removeFirstItem`, modifier getters, and implementations inside `applyDamage`,
  `resolveMonster`, `resolveShield`, `resolveHeal`, `resolveGold`, `playCard`, and `checkMonsterPlay`.
  **Before tuning a helper, prove actual runtime reachability.**
- Existing reproducibility:
  - `GAME_TEST_SEED` seeds `_rng`; `GAME_TEST_LEVEL` sets level 1–6; `GAME_TEST_STATUS=win|lose`
  - `GAME_TEST_SEED` reproduces random stream only if generated board and player choices match;
    it is not full replay
  - `tools/compare/` has seeded screenshots, canonical states, side-by-side diff, heat map, self-control;
    outputs are trend-only, not pixel-perfect
  - `make test` uses doctest; logic has no Raylib; many pure logic tests already exist
  - `make debug` currently means `-g -O0 -DDEBUG`, **not** `GAME_DEBUG_TOOLS`
  - no in-game debug overlay currently exists
  - project `save.json` is account persistence, not scenario persistence; isolate tests
- `save.json` and `assets/` are inside repo root; run scenario tests in a temporary working directory
  with an asset symlink/copy and isolated `save.json`.

## What needs debugging and tweaking

### Gameplay correctness

- active and passive monster damage; shield absorption; overflow; HP/shield clamping
- shield set versus shield add; healing clamps; effective max HP; shield/heal/gold value
- `RingOfVitality`, `CursedShield`, `RingOfCourage`, `RingOfProtection`, `RingOfGreed`
- `Athelas`, `DragonWing`, `Emerald`, `Amethyst`, `Ruby`, `InvisibilityCloak`, `MonsterEye`
- `Carrot`, `Apple`, `Horn`, `Scales`, `Fossil`, `MonsterSkull`, `RawMeat`, `RottenMeat`,
  `ShinyShield`, `RustyShield`, `MonsterEgg`, `Omelette`
- item duplicates, removal, consumption, `allowMultiple`, max stacks, item triggers, item ordering
- `checkMonsterEggCombo`, `spawnLoot`, replacement loot, killed-monster re-enrichment
- boss, end, chest, biome transitions; `inChest`; `chestType`; `chestRowsRemaining`; visited biomes
- current biome, current level, current row/col; current/valid drop; generated scenario reproducibility
- `GameStatus` transitions; `nextTurn`; `die`; `applyAthelas`; `checkMonsterPlay`
- win/lose scoring; `goldEarned`; `calculateScore`; hero unlock economy
- random legal-choice behavior; whether every row always has a legal drop; random stream reproducibility

### Balance and design

- per-hero HP, shield, cost, starting items, locked status, hero-specific value
- level rates: `monsterRate`, `shieldRate`, `healRate`, `goldRate`, `itemRate`
- `cardsPerRow`; `rows`; `monsterValues`; boss value; shield/heal/gold generated ranges
- monster distribution per biome; monster values per level; difficulty curves; boss scaling
- chest configuration; `chest` vs `golden_chest`; chest sub-level rates; chest injection counts
- item effect magnitudes; item spawn rates; economy; scoring; hero unlocks
- spawn-rate modifiers `horn`, `scales`, `fossil`; `spawnLoot` result distribution
- animation duration; readability; fog; hidden information; inventory clarity; choice pacing
- accidental imbalance: items never picked; overpowered items; monster-heavy boards; stalls;
  unreachable content; ineffective items; dominant heroes; excessive or insufficient rewards

### Rendering and UX

- hit targets; drag source; `_hoveredCol`; `_hoverValid`; current + valid drop; active row
- hero center, snap positions, death, attack, snap, monster attack animation
- card name/value; sprite source/dest rectangles; frame type; sprite scaling; transparency
- empty vs consumed vs fogged vs hidden cards; `drawMap`; HUD; inventory; hero panel
- letterbox scale; `virtualMousePosition`; raw vs virtual mouse; `Layout::dstRect`; `scaleX/Y`
- render-target and final screenshot; animation settling; generated content vs layout mismatch
- missing textures; invalid atlas rectangles; sprite atlas region shared across values
- sound key presence; sound triggering; `playSfx`; audio mute/slowdown if implemented

### Robustness

- malformed JSON; wrong types; unknown slugs; unknown `CardType`; missing art; missing items;
  missing hero; missing monster; missing monster value; empty monster pool; invalid `rows`;
  invalid `cardsPerRow`; negative/zero rates; invalid sprite; invalid scenario
- `weightedPick` with total weight 0 or negative; fallback `rates.back()` on empty input;
  `pickCardValue` on empty monster pool
- out-of-range row/column; invalid restore; inconsistent `currentLevel`; invalid `CardSlot`
- `save.json` corruption; default account migration; account hero source conflicts
- resource reload failure; restoring last good JSON/asset; reentrant reload; frame-boundary reload

---

# Category research and choices

## 1. In-game debug overlays

### Recommended approach

**Dear ImGui + `rlImGui`, development-only, matching Raylib 6.0.**

Research checked:

- [`raylib-extras/rlImGui`](https://github.com/raylib-extras/rlImGui/)
- [`rlImGui` Raylib 6.0 tag](https://github.com/raylib-extras/rlImGui/tree/Raylib_6_0)
- [Dear ImGui](https://github.com/ocornut/imgui)
- [Raylib + Dear ImGui debugging](https://rodneylab.com/using-raylib-with-dear-imgui/)
- [Raylib debug kit research](https://github.com/binRick/raylib-debug-kit): JSONL logging, screenshots,
  reproducible runs, overlay; not required for first implementation

`rlImGui` `Raylib_6_0` currently pairs Raylib 6.0 with Dear ImGui 1.92.7. Pin compatible versions
before implementation; recheck upstream because research is time-sensitive.

### Suggested compile-time and runtime controls

- `GAME_DEBUG_TOOLS`
- F3 toggle
- render-only mode
- live-edit mode
- game-space debug rendering toggle
- screenshot
- pause / step / slow motion / skip animation
- filters/search in tables

F3 is unused; F11 and Alt+Enter already toggle fullscreen.

### Rendering layout

1. **Game-space debug rendering** inside `BeginTextureMode(layout.renderTexture)`:
   - grid cells; hit rectangles; current and valid drop; hover; drag
   - hero and active-row positions; snap/death/attack locations
   - card source/dest rectangles; sprite rectangles; frames
   - fog; hidden; consumed; empty; generated card type; value; slug
   - render-target bounds; safe area; virtual-coordinate labels
2. **Developer panels** after compositing `layout.renderTexture`, inside `BeginDrawing`, at native
   window scale:
   - inspection; controls; scenario; event log; telemetry; performance
   - leave `layout.screenToVirtual()` for game input only

This avoids forcing native-scale ImGui panels through 960×540 letterboxing.

### Input

- Use `rlImGui` event processing.
- Check `ImGui::GetIO().WantCaptureMouse` / `WantCaptureKeyboard`.
- Suppress game mouse/drag/keyboard when ImGui wants input.
- Keep game-space mouse inspection via `virtualMousePosition()`.
- Show raw screen mouse and `virtualMousePosition()`.
- Do not let F3 accidentally trigger game actions.
- Route debug actions through explicit APIs, not render-side mutation.

### Panels

#### Runtime

- FPS; `GetFrameTime`; `GetFPS`; update/draw time; p50/p95/p99; worst frame
- frame number; render target; window; `Layout::dstRect`; `scaleX/Y`
- active screen; debug toggles; render memory if available

#### Game State

- `GameStatus`; hero; `currentLevel`; `currentRow`; `currentCol`
- `currentBiome`; `visitedBiomes`; `inChest`; `chestType`; `chestRowsRemaining`
- HP/current/max; shield; gold; `goldEarned`; inventory; `athelasUsed`
- `calculateScore`; `goldEarned`; `currentLevel`; win/lose state
- `_isDelaying`; `_delayTimer`; other timer values

#### Effective Player

- `calcMaxHp`; heal/shield/monster modifiers; `getHeroLifeMaxModifier`
- `getMonsterCardModifier`; `getHealCardModifier`; `getShieldCardModifier`; `getNbRowsHidden`
- active item list; duplicate counts; effects currently triggered; item-specific state
- clamps: HP `0..effectiveMax`; shield `>=0`; gold `>=0`

#### Board

Full generated board including empty, hidden, consumed, revealed, placed, monster, shield, heal,
gold, item, drop, place, biome, end; row/col; type; slug; value; name; description; sprite;
`placed`; `consumed`; `revealed`; `rowVisible`; `rowFog`; `nbRowsHidden`; current + legal targets;
generated vs enriched; monster biome; replacement loot; rendered vs hidden.

#### Card Art

- atlas `cards`; source rectangle; destination rectangle; `spriteW/H > 0`
- atlas dimensions; sprite in bounds; source-rectangle overlay; frame key; `hasTex`
- `CardFramePurple`, `CardFrameRed`, `CardFrameGray`, `CardFrameYellow`, `HeroFrame`, `ChestFrame`,
  `LightFrame`, `CardBack`, `Icons`
- sprite scale; `margin`; name/value; transparent/cropped checks; missing resource warning

#### Turn Trace

Before/after snapshots for HP, shield, gold, inventory, current row/col, current level, `consumed`;
chosen row/col; `Card`; `CardEffect`; `CombatResult`; incoming damage; shield absorbed; overflow;
shield remaining; HP damage; heal; shield; gold; message; `soundEffect`; `monsterAttacked`;
active vs passive; `checkMonsterPlay`; `nextTurn`; `resolveCard`; `resolveMonster`; `resolveShield`;
`resolveHeal`; `resolveGold`; `resolveItem`; `resolveDrop`; `resolvePlace`; `resolveBiome`; `resolveEnd`;
triggered items; `spawnLoot`; replacement `nextSlot.card`; `enrichBoard` changes.

#### Animation

`_cardDying`; `_monsterAttacking`; `_snapping`; `_dragging`; `_dyingCard`; `_attackingCard`;
`_dragPosition`; `_dyingRow/Col`; `_attackingRow/Col`; `_snapStart`; `_snapEnd`; timer/duration;
`VisualEffect`; `AnimState`; current frame; paused; slow motion; skip animation.

#### Items

Searchable inventory; slug; type; name; description; value; duplicates; `CardType::Item`;
`CardType::Drop`; add known item; remove; clear; verify active effect; verify production call sites.

#### RNG / Replay

Seed; generated board hash; current level; row; choice number; recorded choices; event JSONL;
snapshot; restore; replay; regenerate same seed; regenerate new seed; random-draw log;
initial board + choice sequence + RNG seed + hero + inventory + scenario.

#### Level

`LevelConfig`; level number; generated type histogram; monster value histogram; shield/heal/gold
histogram; `cardsPerRow`; `monsterRate`; `shieldRate`; `healRate`; `goldRate`; `itemRate`;
`monsterValues`; chests; items; boss; biome; `getLevelConfig`; `getChestConfig`; generated vs
intended; actual observed rate; reset/regenerate; export scenario.

#### Scenario

Choose hero; level; seed; HP; shield; max HP; gold; inventory; starting items; current row/col;
biome; `inChest`; `chestType`; set/clear/consume/inject/replace slot; type; slug; value; name;
description; sprite; force monster/shield/heal/gold/item/drop/place/biome/end; force boss; force
loot; force replacement; reset; regenerate; snapshot; export; scenario name; assertions.

#### Assets

Loaded key; source path if added; dimensions; frame; sound; font; `hasTex`; `hasSnd`; `hasFnt`;
failed loads; missing resources; reload state; last-good resource; `cards`; `icons`; fonts; MP3.

#### Logs

Event log; warnings; invalid JSON; unknown slug; missing art; silently used defaults; fallback sprite;
malformed level; invalid item; `CardRegistry::getMonster` closest-sprite fallback; empty registry;
resource load failure; render diagnostic; reproducibility metadata.

### Lighter fallback

If ImGui integration is delayed:

- `DrawFPS`, rectangles, grid, labels, current/hover state
- state dump to stdout or `build/debug/`
- hotkeys for reveal hidden, regenerate, reset, screenshot, dump JSON
- temporary HUD key/value output for one investigation

Do not create a custom full widget toolkit.

### Suggested debug API

```text
debugSnapshot()
debugRestore(snapshot)
debugInjectCard(row,col,card)
debugReplaceCard(row,col,card)
debugClearCard(row,col)
debugConsumeCard(row,col)
debugAddItem(slug)
debugRemoveItem(slug)
debugSetPlayer(...)
debugRegenerate(seed)
debugReloadData()
debugReloadAssets()
debugCaptureScreenshot(...)
```

Requirements: validate row/column; preserve `CardSlot` fields; re-run `enrichBoard`; avoid stale
rendering; avoid changing randomness merely by enabling debug; separate rendering from mutation.

### Screenshots

Raylib checked through Context7 for Raylib 6.0: `TakeScreenshot`, `GetFrameTime`, `BeginTextureMode`,
`LoadImageFromTexture`. `LoadImageFromScreen`, `DrawFPS`, `GetFPS`, `UnloadTexture`, render-texture
APIs are available in researched Raylib materials; verify exact call timing in implementation.

Modes:

- final window
- raw 960×540 render target
- render target + debug
- card/atlas region
- scenario + screenshot + event trace + seed + level + hero + frame
- screenshot at frame N

Capture names should include scenario, seed, level, hero, revision, frame. Reuse `tools/compare/`.
Do not require pixel-perfect diffing because current comparison itself reports noise and generated
content differences.

---

## 2. Level editors

### Current model

A general tilemap editor is not the best initial fit. Current levels are **generated card
distributions**, not authored tiles. `LevelConfig` tunes random generation; `CardSlot` scenario
injection paints specific generated cards; `CardType`, `Card`, `ItemRegistry`, `CardRegistry`,
`BiomeRegistry`, boss/end injection, chest logic, `spawnLoot`, and `enrichBoard` must match.

### External editors checked

- **[Tiled](https://github.com/mapeditor/tiled)** — flexible tile/entity levels + JSON; requires adapter;
  not best initial investment
- **[LDtk](https://ldtk.io/)** — grid + customizable entities + hot reload; rich JSON; requires adapter;
  no automatic C++ integration
- **[GridMapper-Raylib](https://github.com/SatoriSh/GridMapper-Raylib)** — simple grid painting/export;
  not card-game semantics
- **[Moura Editor](https://paspallas.itch.io/moura-editor)** — full tilemap/entity/collision editor;
  overkill unless boards become tilemaps
- **[Card Game Generator](https://github.com/1j01/card-game-generator/)** — card rendering/export research
- **[Oreste](https://www.ayxza.com/en/project-oreste/)** — visual + blockly + code rules; separate platform
- **[Cardstock-style automated playtest](https://cardstock.studio/playtest-simulator)** — scenario,
  replay, paired-seed A/B, card analytics; custom pure-logic simulator is simpler here

### Phase 1: validated JSON + hot reload

1. Schemas for `cards`, `items`, `heroes`, `levels`, `biomes`, scenarios.
2. Parse/validate into **temporary registries**; atomically swap only on success.
3. Keep current working data on invalid reload.
4. Diagnostics with file, JSON path, expected/actual, unknown slug, invalid type/value/range.
5. Validate `CardType`; `Card` fields; `slug`; `name`; `description`; sprite bounds; atlas dimensions;
   `CardRegistry` type/value entries; `ItemRegistry`; `HeroRegistry`; `BiomeRegistry`.
6. Validate hero starting items, monster pools, `monsterValues`, `cardsPerRow`, `rows`, rates,
   level number, biome level, biome slugs, `Cards::Boss`, `Cards::End`, `Cards::Chest`,
   `Cards::GoldenChest`, `Cards::Item`, `Cards::Drop`, `Cards::Forest`, `Cards::Cave`,
   `Cards::EnchantedLands`, `Cards::Desert`, `Cards::Abyss`, `Cards::Underworld`, other slugs.
7. Check monster values against per-biome art or explicitly permit current closest-sprite fallback.
8. Check `CardRegistry::getMonster` value `0` behavior when `monsterValues` is empty.
9. Check `weightedPick` total > 0; no empty `rates`.
10. Choose policy for `allowMultiple`.
11. Choose policy for item `type=drop` vs `CardType::Item`.
12. Hot reload at frame boundary; manual reload hotkey first.
13. Re-enrich generated/current board only after successful reload; explicitly choose re-generate vs re-enrich.
14. Unit tests + screenshots + invalid-fixture tests + repeated reload tests.

### Phase 2: custom generated-board scenario editor

Proposed scenario schema:

```json
{
  "name": "boss-surrounded",
  "hero": "headless-knight",
  "level": 4,
  "seed": 42,
  "starting_items": ["monster-skull"],
  "player": {
    "health": 5,
    "max_health": 15,
    "shield": 2,
    "gold": 20
  },
  "biomes": ["underworld"],
  "level_config_overrides": {
    "monster_rate": 113,
    "shield_rate": 29,
    "heal_rate": 29,
    "gold_rate": 29,
    "item_rate": 1
  },
  "board_mode": "generated-with-overrides",
  "operations": [
    {
      "op": "set",
      "row": 0,
      "col": 1,
      "card": { "type": "monster", "value": 9 }
    },
    {
      "op": "set",
      "row": 13,
      "col": 1,
      "card": { "type": "monster", "value": 11 }
    },
    { "op": "clear", "row": 0, "col": 0 }
  ]
}
```

Board modes: `generated`, `generated-with-overrides`, `scripted`.  
Card types: `monster`, `shield`, `heal`, `gold`, `item`, `drop`, `place`, `biome`, `end`.  
Operations: `set`, `clear`, `consume`, `replace`, `add`, `remove`.  
Chest slugs: `chest`, `golden_chest`.  
All values are proposals, not currently supported.

Editor requirements:

- generated vs edited before/after view
- click cell; type/slug/value; name/description/sprite; `consumed`; `placed`
- choose monster biome; re-enrich; preview actual rendering
- inject shield/heal/gold value; item slug; chest type; boss; biome; end; replacement loot
- reorder operations; apply after `generateBoard` + `enrichBoard`
- choose `LevelConfig`; `getChestConfig`; `getAvailableBiomes`; scenario `level`
- save/load; duplicate; reset; export current board; export scenario
- assertions; notes; screenshot; event trace; regression test conversion
- invalid operation reporting; valid row/col; valid `CardType`; valid slug; valid `CardType::Place` slug;
  `CardType::Biome` slug; `CardType::EndCard` constraints; valid level; boss availability; art

### Required data-driven level refactor

- Convert `LevelData` → `LevelConfig`
  - `nbCardsByRow[1]`, `[2]`, `[3]` → `cardsPerRow[0..2]`
  - `monsterValues` ordered map values → vector preserving duplicates
  - `rows`, `monsterRate`, `shieldRate`, `healRate`, `goldRate`, `itemRate`
- `GameScreen::generateBoard()` → `_regs.levels.getLevel(level)` + conversion/override
- `checkMonsterPlay()` → use active `LevelConfig`, especially chest/scenario
- `checkMonsterPlay()` currently uses `getLevelConfig`, not `getChestConfig`, for replacement loot;
  verify chest monster scenario before changing
- `getChestConfig(chestType,level)`
- `MAX_LEVEL` → registry size after verifying rendering/game assumptions
- Preserve `SLOTS_PER_ROW=3` unless expanding rendering/input/map/tests
- Remove duplicated `getLevelConfig` / `assets/data/levels.json`
- Source hero stats/starting items from `heroes.json`; preserve/migrate existing `save.json`
- Separate source data, generated outputs, scenario files; don't reuse account `save.json`

### What stays C++ vs data-driven

Core language/framework constants stay C++. Candidates for data-driven tuning: level rates; monster
pools; monster weights; chests; board injection counts; `cardsPerRow`; hero HP/shield/starting items;
item effects; generated-value ranges; scoring; `spawnLoot`; animation duration; rendering scale;
biome availability; per-card spawn rules; per-item effects. Currently many are hardcoded.

---

## 3. Asset pipeline

### Current structure

```text
assets/img/       # packed PNG atlas + frames + icons
assets/audio/     # MP3 effects
assets/fonts/     # TTF fonts
assets/data/      # JSON registries
src/core/slugs.h
src/core/res_keys.h
src/data/game_data.cpp
```

`cards.png` + per-value `sprite` rectangles are already a packed atlas. No packer configuration or
source-art directory is currently visible. Since all current checked rectangles are in bounds,
start with **validation, render tests, reproducibility**, not replacement.

### Proposed pipeline

```text
source art → validate → pack → emit/update rectangles → validate runtime references
          → render test → development hot reload → release package
```

```text
art/source/art/
art/source/audio/
art/source/fonts/
art/exported/                # individual frames
assets/img/                  # runtime output
assets/audio/                # runtime output
assets/data/                 # validated source/generated data
build/assets/                # generated output
schemas/
tools/asset_pipeline/
```

### Candidate tools researched

- **[TexturePacker CLI](https://www.codeandweb.com/texturepacker/documentation/commandline.md)**
  - pack folder or `.tps`; `--data`; `--sheet`; `--format`; `--force-publish`
  - incremental rebuild if timestamps/settings/version change
  - output format adapter required; **not drop-in** for current schema
- **[Aseprite CLI](https://gamedev.nicedx.com/aseprite-cli-export-spritesheet-pipeline/)**
  - `aseprite --batch --sheet ... --data ...`
  - `--format json-array`; `--sheet-type packed`; `--list-tags`; `--list-slices`
  - Makefile patterns; only if Aseprite is used
- **free-tex-packer / `free-tex-packer-cli`** — evaluate current docs/version; PNG packing
- **Custom validator + packer** — best first step for current scale
- **[Asset hot-reload research](https://flukz.org/devlog/asset-pipeline-shmup-dev/)** — watch source
  outputs; reload changed assets; preserve state; asset reload before full code hot reload
- **[Raylib hot-reload research](https://github.com/tyqualters/raylib-hot-reload-cpp)** — code reload
  exists separately but full C++ hot reload is not required here
- **[Raylib resource safety research](https://github.com/RobLoach/raylib-cpp/issues/299)** — RAII and
  ownership caution for shared `Texture2D`; current `ResourceManager` owns resources and returns refs

### Asset checks (`check-assets` / `check-data`)

1. PNG validity; readable source/output; dimensions
2. sprite rectangle integer; in bounds; `x+w <= atlasWidth`; `y+h <= atlasHeight`
3. `w/h > 0` unless explicitly allowed; source rectangle; trim/pivot consistency if packer trims
4. padding/extrusion only after checking edge bleeding; preserve shared rectangles if intentional
5. packed output matches packer output if generated; no stale generated files
6. all card type/slug/value combinations; shield/heal/gold values; monster per biome; boss value;
   `CardRegistry::getMonster` fallback policy
7. frame keys; `CardType` rendering; `SpriteRects::Icons`; `icons.png`
8. hero sprites; item sprites; item `type`; `allow_multiple`; `starting_items`; `monster-egg`;
   `omelette`; `CardType::Drop`; `CardType::Item`
9. `slug` consistency with `game::Cards::*`, `game::Heroes::*`, `game::TexKeys::*`, `game::FntKeys::*`
10. no duplicate output key; current key-from-filename scheme would collide on duplicate stems
11. JSON shape/type validity; no silently swallowed parse errors; no silently used defaults
12. invalid levels; invalid biome; invalid monster pool; invalid `monster_values`; invalid `cardsPerRow`
13. font validity; glyphs; render sizes; font atlas rebuild needs
14. MP3 validity; `Sfx` mapping; `sfxMap`; `hit`, `shield`, `equip`, `deal-card`, `chest`, `coins`,
    `lose`, `win`; explicitly intentional no-op sounds
15. screenshot render test for every card type/value, item, hero, biome, chest, boss, end, monster,
    every biome, fog/consumed, name/value, frame, scale
16. original art preserved; generated output reproducibility; CI drift check if outputs are committed

### Hot reload requirements

- Frame boundary; main thread; no reload mid-draw
- `UnloadTexture` + `LoadTexture`; `UnloadFont` + `LoadFont`; `UnloadSound` + `LoadSound`
- Reload only changed key/file; load replacement first; swap after success; unload old after no references
- Last-good resource; no invalid GPU handle; no map insertion invalidation while refs are held
- Render target/layout resources separate; don't accidentally reload `Layout::renderTexture`
- PNG + generated atlas + rectangle JSON + MP3 + TTF + JSON data are separate reload types
- Re-apply validated registry; atomically swap; rebuild enrichment; no partial registries
- Rebuild font atlas if required; flush relevant cached texture/frame resources
- Manual reload hotkey; then automatic watching
- Development only; no shipping watchers

### What not to do

- Do not replace `cards.png` just because packer exists
- Do not require full `.aseprite`, `.svg`, `.png` source loading at runtime
- Do not migrate MP3→WAV unless needed; current loader is MP3-only
- Do not adopt full C++ code hot reload
- Do not convert current numeric rectangles to generated names without changing rendering/schema

---

## 4. Profilers

### First choice: Tracy

**[Tracy Profiler](https://github.com/wolfpld/tracy)** research confirms real-time, nanosecond-resolution,
frame + hybrid sampling profiling for games; separate viewer; `FrameMark`; `ZoneScoped`; `ZoneScopedN`;
zone coloring; `ZoneScoped` as first line; `FrameMark` at frame end; `TRACY_ENABLE` for **whole project**;
profile **optimized** builds; matching client/server versions; memory, locks, screenshots, CPU/GPU;
inclusive vs self time; flame chart vs aggregated flame graph; sampling vs instrumentation;
intermittent frame stutter requires instrumentation; perf finds broad hotspots.

Sources:

- [Tracy repository](https://github.com/wolfpld/tracy)
- [Tracy manual](https://github.com/wolfpld/tracy/blob/master/manual/tracy.tex)
- [Profiling C++ in 2026](https://wrocpp.github.io/toolset/profiling-cpp-2026/)

### Minimal instrumentation

- `main` frame; `ScreenManager::update`; `ScreenManager::draw`
- `GameScreen::update`; `GameScreen::draw`
- `GameScreen::generateBoard`
- `logic::generateBoard`; `pickCardType`; `pickCardValue`
- `data::enrichBoard`
- `CardRegistry::getCard`; `CardRegistry::getMonster`
- `ItemRegistry::getItem`
- `logic::playCard`; `logic::resolveCard`; `logic::resolveMonster`; `logic::checkMonsterPlay`;
  `logic::spawnLoot`
- `render::drawBoard`; `render::drawCard`; `render::drawCardBack`; `render::drawHeroOnBoard`;
  `render::drawHeroPanel`; `render::drawMap`; `render::drawHud`
- `ResourceManager::loadAll`; screenshot; hot reload

Metrics: frame; update/draw; board generation; per-card; `GetFrameTime`; p50/p95/p99; max; memory;
allocation in `generateBoard`, `enrichBoard`, event logging, rendering strings; accidental per-frame
reloads; `enrichBoard` scans; full-board scans. Board is small but prove it.

### Build/profile targets

- Separate optimized `make profile`, not `make debug`
- `-O2 -g`, `-DTRACY_ENABLE`, `-fno-omit-frame-pointer`
- `make sanitize` separate; ASan + UBSan
- `make check-data`, `make check-assets`
- normal builds remain `GAME_DEBUG_TOOLS=0`, `TRACY_ENABLE=0`, no verbose output/hot reload
- don't use `-O0` + `-DDEBUG` to infer release performance

### Other profilers

- **`perf` + FlameGraph** — no-code-change CPU sampling; `-O2 -g`; `-fno-omit-frame-pointer` or
  `--call-graph dwarf`; `perf record -g`; `perf script`; `stackcollapse-perf`; `flamegraph`;
  `perf report`; sample representative scenario; before/after identical conditions
- **Perfetto** — richer multi-process/kernel tracing; overkill currently
- **Intel VTune / Very Sleepy / Hotspot** — after Tracy/perf identify CPU hotspot
- **Valgrind Callgrind + KCachegrind** — exact call counts, slower diagnostic runs; short scenario
- **Valgrind Memcheck / Heaptrack / LeakSanitizer** — memory correctness/leaks
- **[RenderDoc](https://renderdoc.org/docs/getting_started/quick_start.html)** — inspect one frame:
  event browser; API calls; draw calls; pipeline state; bound textures; source/dest rectangles;
  render-target output; shader inspection if applicable; raylib batches; verify Linux GL support
- **`apitrace`** — GL trace fallback
- **ASan + UBSan + make test + scenario tests** — correctness
- **Simple `DrawFPS` / frame HUD** — initial triage

### Frame-budget starting targets (not current measurements)

- p95 < 12 ms; p99 < 16 ms; investigate p99/worst > ~16.67 ms
- separate measurement for board generation / level transitions vs steady-state
- compare same build, scenario, seed, hero, inventory, level, window size
- screenshots/debug rendering/profiling overhead excluded unless measuring those features
- record variance; don't infer from one frame

---

## 5. Real-time visualization

### Recommended layers

1. Dear ImGui live inspector
2. **ImPlot** (`https://github.com/epezent/implot`) rolling time series + histograms + heatmaps,
   matching already chosen ImGui; `ImPlot::CreateContext`, `ImPlot::DestroyContext`, `BeginPlot`,
   `EndPlot`, `PlotLine`, `PlotBars`, `PlotScatter`, `PlotHistogram`, `PlotHeatmap`, `SetupAxis`,
   `SetupAxisLimits`, rolling `ScrollingBuffer`; requires verifying 16-bit/32-bit index settings
3. simple custom sparkline if extra dependency is not justified
4. structured **JSONL event log**
5. existing `tools/compare/`
6. headless Monte Carlo aggregate reports

### Real-time plots

- FPS/frame-time scrolling; p95/p99/worst; update/draw/debug/screenshot breakdown
- HP; shield; effective max; incoming damage; shield coverage; shield overflow; HP margin
- gold generated/earned/total; item counts; inventory; duplicates; modifiers
- current row/level; death row/level; level 1–6; chest; boss; end
- damage/healing/shield/gold per turn; active/passive; shield absorbed; overflow
- card-type histogram; monster value; shield/heal/gold value; per-board generated; consumed
- `spawnLoot`; replacement loot; configured vs observed rates
- item pickups; item effects; item value; items never picked; overpowered items; combo
- `MonsterEgg`; `Omelette`; `Amethyst`; `Ruby`; `Emerald`; `RingOfCourage`; etc. trigger timeline
- `currentRow`; `_hoveredCol`; `_hoverValid`; `_dragging`; legal drop rate; chosen column distribution
- animation timers; delays; skipped animation; `VisualEffect`
- random draws; seed; scenario; replay markers; event id

### Structured event log

```text
run_start(seed,hero,level,starting_items,scenario)
board_generated(level,biome,seed,board_hash,card_type_counts,monster_values)
card_played(level,row,col,card,choice_number)
card_resolved(effect,before,after,triggered_items)
monster_active(value,damage_in,shield_absorbed,overflow,athelas,...)
monster_passive(value,damage_in,shield_absorbed,overflow,...)
monster_replaced(replacement_loot)
item_added(item)
item_removed(item,reason)
item_combo(combo)
shield_changed(reason,before,after)
heal_applied(reason,before,after)
gold_added(reason,amount,before,after)
level_started(level,biome,config)
level_completed(level)
chest_entered(chest_type)
chest_exited(...)
win(...)
lose(...,reason,death_row,death_level)
warning(...)
```

Fields: event id; turn; frame; timestamp; seed; scenario; level; row; col; status; hero; inventory;
before/after; source; random draws. Keep logs in `build/debug/`; not source control.

### Monte Carlo balance simulation

Add `src/tools/balance_sim.cpp`, **no Raylib**, using `generateBoard`, `playCard`, `resolveCard`,
`spawnLoot`, `getLevelConfig`, `getChestConfig`, `calcMaxHp`, item helpers, `checkMonsterPlay`,
`nextTurn`, `die`, `checkMonsterEggCombo`, `applyDamage`. Current pure logic makes this practical.

Research checked:

- [Monte Carlo collaborative card-game balancing](https://doi.org/10.1109/sccc67219.2025.11420773)
- [RECYCLE / CARDSTOCK](https://gapdjournal.com/issues/issue-2-1/issue-2-1-sample-09-recycled.pdf):
  automated playtesting; random + intelligent bots; game length; turn advantage; dead cards;
  stalls/loops; replay; scenario tests; paired seeds; A/B; branching factor; strategy
- [Cardstock Studio](https://cardstock.studio/playtest-simulator): 5,000 games; win rates; game
  length; stalls/loops; dead cards; replay; scenario tests; paired-seed A/B; metrics; card analytics
- [Monte Carlo for game design](https://boardsandbarley.com/2013/09/17/monte-carlo-simulations-for-game-design/)

Bot policies: random legal; safe; aggressive; item seeker; heal/shield conservative; gold economy;
monster avoid where possible; choose shield/heal/gold/item; prefer boss? No boss choice exists; baseline
human-like; multiple bot strengths. Bots test mechanics, not fun.

Metrics per hero/level/scenario/configuration:

- win/loss/death; reach level; reach end; boss kill; final HP/shield/gold/inventory/score
- min/max/mean/variance + confidence intervals; run length; per-level length; chest rate
- damage/healing/shield/gold; shield absorbed; overflow; killer monster; damage by monster value;
  active/passive; boss damage; `Athelas`; `RingOfCourage`; `Emerald`; etc.
- item pickup/usefulness; generated vs consumed; card type exposure; shield/heal/gold values;
  monster value; replacement loot; items blocking other rewards; `spawnLoot`
- death curves; survival curves; stalls; loops; invalid choices; empty choices

Experimental design: same seeds; paired A/B; shared generated boards if possible; sweep one parameter;
sweep `monsterRate`, `shieldRate`, `healRate`, `goldRate`, `itemRate`, `cardsPerRow`, `monsterValues`,
hero stats, starting items, item magnitudes, `level`, `chest`, `scoring`; baseline comparison;
variance; scenario corpus; human playtesting for fun, clarity, agency after mechanical problems.

### Existing comparison harness

Current `tools/compare/`:

- canonical `01-home`, `02-board`, `03-play`, `04-level2`, `05-win`, `06-lose`, repeat controls
- seeded RNG; `GAME_TEST_SEED=42`; screenshots; scenario states; side-by-side + diff + RMSE/AE
- `GAME_TEST_LEVEL`; `GAME_TEST_STATUS`; web `Vue` store for comparison
- screenshot output in `build/compare/`
- canonical captures stable states; animation disabling / screenshot noise considerations
- `LIBGL_ALWAYS_SOFTWARE=1`; Xvfb; XTEST; process cleanup; isolated `save.json`
- not yet event trace/full replay/balance/profiling

---

# Implementation steps

## Phase 0 — quick infrastructure

1. Add `GAME_DEBUG_TOOLS`.
2. Add F3 Dear ImGui + `rlImGui`; use `Raylib_6_0`.
3. Read-only overlay first: FPS; frame time; state; player; effective modifiers; inventory; full
   board; current+valid; animation; last effect; level/seed; assets.
4. Add screenshot.
5. Expand reproducibility env: `GAME_TEST_HERO`, `GAME_TEST_SEED`, `GAME_TEST_LEVEL`,
   `GAME_TEST_SCENARIO`, `GAME_TEST_RELOAD`, `GAME_TEST_STATUS`, isolated `save.json`.
6. Add invalid JSON/resource diagnostics.
7. Add `make check-data`; sprite bounds; type/slug; references; hero/item; biomes; monster pools;
   `CardType`; `Card`; `LevelConfig`; malformed fixtures; tests.
8. Add `make profile` + Tracy.
9. Add `make sanitize`.
10. Reuse/extend `tools/compare/`; name outputs; preserve current noise-floor philosophy.

## Phase 1 — scenarios + tuning

1. Snapshot/restore `GameState`, `_rng`, animation, drag, current row/col, current level, current biome,
   `inChest`, `chestType`, `chestRowsRemaining`, `visitedBiomes`, inventory, `athelasUsed`,
   `goldEarned`, effects, screen state if needed.
2. Inject/clear/consume/replace cards; replace slot; re-enrich; safe row/col; `CardType`; slug;
   `placed`; `consumed`; `revealed`.
3. Add player/inventory/level/hero editing; effective HP/shield/gold; starting items.
4. Apply to current board; regenerate from seed; reset.
5. Event trace; `CardEffect`; `CombatResult`; before/after; triggered item list; `spawnLoot`;
   `checkMonsterPlay`; `nextTurn`; `resolve*`; active/passive.
6. Replay log; scenario export; scenario test conversion.
7. Sliders for `LevelConfig`, hero stats, animation, rendering; only after safe validation.
8. Hardcoded-value audit; data-driven refactor.
9. Hot reload validated JSON; changed assets; safe restore.
10. Regression tests generated from accidental bugs/scenarios.

## Phase 2 — level/balance editor

1. Wire `LevelRegistry`.
2. `LevelData` → `LevelConfig`.
3. Schema-validated scenario + level + hero + item + card data.
4. Custom ImGui generated-board editor.
5. `generated`, `generated-with-overrides`, `scripted`.
6. Chest scenarios.
7. Biome; `getAvailableBiomes`; `visitedBiomes`.
8. Source `heroes.json`; migrate `save.json`.
9. `allowMultiple`; `type=drop`; description accuracy.
10. Histograms; actual-vs-intended; export; screenshot; generated board hash.
11. External Tiled/LDtk adapter only if board model changes.

## Phase 3 — asset pipeline

1. `check-data` + `check-assets`.
2. Preserve `cards.png` + rectangle schema.
3. Validate/render all current sprites.
4. Reproducible packing for individual source art.
5. Choose TexturePacker / free-tex-packer / custom / Aseprite based on artist needs.
6. Adapter to current JSON rectangles; generated output drift; CI checks if committed.
7. Hot reload resources; `ResourceManager`; last good; keying; invalid resource checks.
8. Font + audio validation; `Sfx`.
9. Padding/extrusion only if actual edge bleeding; trim/pivot if needed; verify scaling/filtering.
10. Keep generated outputs separate; atomic reload; screenshot + unit + render regression.

## Phase 4 — aggregate analysis

1. Headless simulator; seeded runs; scenario fixtures.
2. Bots; metrics; A/B; paired seeds; sensitivity sweeps; variance.
3. ImPlot or offline reports; scenario regression; human playtest.

---

# Acceptance criteria

- [ ] Development-only `GAME_DEBUG_TOOLS`; no debug/profiler/reload/scenario shipping dependencies
      unless explicitly requested; `make`, `make debug`, `make test`, `make format`, `make format-check`
      remain clean
- [ ] F3 toggles overlay; input is routed safely; debug rendering does not alter gameplay or RNG
- [ ] Full hidden/consumed/empty board inspector; current + valid targets; hero; inventory; status;
      effective values; turn trace; animation; RNG; scenario; rendering; asset diagnostics
- [ ] Snapshot/restore; inject/clear/consume/replace; add/remove item; set player; regenerate; reset;
      scenario export/import; re-enrich; validation
- [ ] Deterministic scenario: seed; hero; level; inventory; starting items; generated board; choices;
      event log; replay; `GAME_TEST_SEED` no longer sufficient but preserved
- [ ] Structured event trace shows `CardEffect`; `CombatResult`; before/after; shield absorption;
      overflow; shield remaining; heal; gold; item triggers; `spawnLoot`; `checkMonsterPlay`
- [ ] Level registry is actually wired; `LevelConfig` + chest + scenario overrides; `LevelData` conversion;
      validated schema; hot reload keeps last-good; no silent malformed JSON
- [ ] Hero/item/card/biome data sourced without conflicting duplicate runtime construction; existing
      saves migrated safely; `allowMultiple` policy explicit
- [ ] `check-data` + `check-assets`; sprite bounds; all references; frames; icons; fonts; audio;
      current 117 in-bound checks become permanent repo checks; render test
- [ ] Asset hot reload for PNG + JSON + MP3 + TTF + generated atlas + rectangle metadata; safe
      unload/load; replacement first; last good; frame boundary; no dangling references
- [ ] Tracy `FrameMark` + scoped zones; `make profile`; p95/p99/frame worst; update/draw; generation;
      render; logic; memory where practical; representative reproducible benchmark
- [ ] `make sanitize`; tests; scenario tests; screenshot; replay; no regression in rendering/pure logic
- [ ] Real-time frame/gameplay plots; histograms; event timeline; current values
- [ ] Headless Monte Carlo; bots; metrics; seeded A/B; paired seeds; sensitivity sweeps; confidence
      intervals; scenario tests; balance report
- [ ] Research findings, external candidates, trade-offs, risks, sources recorded in this task
- [ ] No user changes overwritten; generated artifacts go to `build/`; test `save.json` isolated

---

# Constraints

- **Keep changes consistent** with `AGENTS.md`, `specs/raylib-cpp/05-coding-style.md`, existing naming:
  `camelCase` functions; `PascalCase` types/enums; `_camelCase` members; `enum class`; `#pragma once`;
  `game::`, `game::logic`, `game::render`, `game::data`, `game::anim`; `#include` local + vendor style.
- **No raw new/delete**; no exceptions per project rules; no RTTI; C++17.
- **No render-layer game logic**; no unrestricted render mutation; render remains drawing only.
- **Pure logic** has no Raylib; testable; no I/O in logic; no random global dependence except injected `std::mt19937`.
- **Do not alter RNG consumption/event order** just to add tracing; verify reproducibility before/after.
- **Named constants**, no hardcoded strings for existing slugs; prefer `game::Cards::*`, `game::Heroes::*`,
  `game::TexKeys::*`, `game::FntKeys::*`.
- **Development instrumentation must not change shipping behavior**; no overhead when disabled.
- **Don't change requirements owned by others**; add tests openly if a test itself is wrong.
- **Don't silence errors**; current `catch (...) {}` behavior is specifically a finding, not a pattern to copy.
- **Hard-to-undo actions**: inspect first; back up/snapshot; atomic replace; keep last good; no destructive repo clean.
- **Access is least privilege**; scenario reload reads project data; no secrets; tests use temporary directories.
- **Don't create plan files outside taskpad**; this task was created with `taskpad new`.

---

# Risks and trade-offs

- ImGui adds dependency/build complexity; matching `Raylib_6_0`, input capture, scaling, render ordering,
  shutdown, fonts, and in-game render-target composition need verification.
- Full scenario/level editor can become a project; **start read-only, then small injection, then levels**.
- External Tiled/LDtk are powerful but don't match generated card boards; adapter cost outweighs value
  unless board model changes.
- Hot reload adds watcher/resource lifetime/atomicity complexity; keep development-only and manual first.
- Asset packing can renumber rectangles; preserve current schema; verify shared rectangles, padding,
  trim, pivots, filtering, generated outputs, screenshots.
- Full code hot reload is not recommended; C++ hot reload has separate failure modes.
- Tracy/RenderDoc answer different questions; use Tracy for timing, perf for sampling, RenderDoc for
  rendering, sanitizers for correctness, event trace for gameplay.
- Profiling debug `-O0` builds can mislead; use optimized separate profile target and controlled scenario.
- Simulation finds mechanical balance problems, not fun; human playtesting still needed.
- Bots can behave unreasonably; tune metrics after verifying bot policy + model correctness.
- Event logging can perturb performance or reproducibility; keep optional and verify no RNG/order changes.
- `apply*` helper existing + tested doesn't prove production path; verify call graph.
- Source JSON currently silently falls back; improve diagnostics before relying on live editing.
- `save.json` can conflict with source data; separate runtime account from scenario and test saves.
- Some specs are stale relative to current code; verify actual repo before implementing.

---

# Sources checked

## Raylib + debug UI

- Raylib 6.0 Context7 docs: `TakeScreenshot`, `GetFrameTime`, `BeginTextureMode`, `LoadImageFromTexture`
- Raylib repo: `raysan5/raylib`, vendored version checked at `vendor/raylib/raylib.h`
- `https://github.com/raylib-extras/rlImGui/`
- `https://github.com/raylib-extras/rlImGui/tree/Raylib_6_0`
- `https://github.com/ocornut/imgui`
- `https://rodneylab.com/using-raylib-with-dear-imgui/`
- `https://github.com/binRick/raylib-debug-kit`
- `https://renderdoc.org/docs/getting_started/quick_start.html`

## Profiling

- `https://github.com/wolfpld/tracy`
- `https://github.com/wolfpld/tracy/blob/master/manual/tracy.tex`
- `https://wrocpp.github.io/toolset/profiling-cpp-2026/`
- `https://bigcpp.com/tooling/profiling`
- `https://nanommo.nenuadrian.com/ep008-performance/`
- `https://missing.csail.mit.edu/2026/debugging-profiling/`
- `https://renderdoc.org/docs/getting_started/quick_start.html`

## Real-time visualization

- `https://github.com/epezent/implot`
- `https://gist.github.com/michalpelka/ae39d8884ee9065a9a2266c4fd59d6f9`
- `https://gaijinentertainment.github.io/DagorEngine/dagor-tools/dear-imgui/dear_imgui.html`
- `https://github.com/evwtrentini/raylib-imgui-implot-vscode`
- Existing `tools/compare/README.md`
- Existing `specs/game-comparison-plan.md`
- Existing `specs/game-parity-gap-report.md`

## Level editors

- `https://github.com/mapeditor/tiled`
- `https://www.mapeditor.org/`
- `https://ldtk.io/`
- `https://ldtk.io/docs/game-dev/json-overview/`
- `https://ldtk.io/docs/game-dev/haxe-in-game-api/reloading-data-at-runtime/`
- `https://github.com/SatoriSh/GridMapper-Raylib`
- `https://satorish.itch.io/gridmapper`
- `https://paspallas.itch.io/moura-editor`
- `https://github.com/1j01/card-game-generator/`
- `https://www.ayxza.com/en/project-oreste/`
- `https://cardstock.studio/playtest-simulator`
- `https://cardstock-studio.gitbook.io/docs/test/playtest-flow-overview`
- `https://diceytable.com/docs/editor/item-editors/deck`
- `https://storylets.dev/play/live-link/`

## Asset pipeline

- `https://www.codeandweb.com/texturepacker/documentation/commandline.md`
- `https://gamedev.nicedx.com/aseprite-cli-export-spritesheet-pipeline/`
- `https://flukz.org/devlog/asset-pipeline-shmup-dev/`
- `https://github.com/tyqualters/raylib-hot-reload-cpp`
- `https://github.com/RobLoach/raylib-cpp/issues/299`
- `https://forge-game-engine.github.io/Forge/docs/docs/rendering/texture-atlases`
- `https://github.com/playcanvas/engine`
- `https://github.com/SatoriSh/GridMapper-Raylib`

## Balance testing

- `https://doi.org/10.1109/sccc67219.2025.11420773`
- `https://gapdjournal.com/issues/issue-2-1/issue-2-1-sample-09-recycled.pdf`
- `https://cardstock.studio/playtest-simulator`
- `https://cardstock-studio.gitbook.io/docs/test/playtest-flow-overview`
- `https://www.mtgcarlo.com/how-it-works`
- `https://chitmunk.com/guides/analytics`
- `https://boardsandbarley.com/2013/09/17/monte-carlo-simulations-for-game-design/`

---

# Recommended first concrete slice

Implement **read-only debug overlay + screenshot + reproducible scenario + asset/data validation +
Tracy**, before hot reload or full level editing.

Choice: **custom Cardgame Lab**, not Tiled/LDtk, full C++ hot reload, RenderDoc first, or immediate
atlas replacement. Reuse pure logic and `tools/compare/`. Keep the current working tree's existing
changes intact.

## Notes

- Research completed and plan saved via `taskpad new`; no implementation performed.
- Task created as `T039-cardgame-lab-debugging-tuning-tooling.md`.
- Current repo state inspected: Makefile, source, specs, data, assets, tests scaffolding, existing
  debug hooks, resource manager, rendering, board generation, turn flow, combat, items, level config,
  hero/account loading, screenshot comparison harness.
- Current `taskpad status` before task creation: 37/38 done; Android T036 pending; after T039:
  37/39 done; 2 pending at time of check.
- Verified current sprite atlas bounds read-only: 117 references in bounds; atlas 1689×1479.
- No new external package versions were installed; version-specific integration must be checked
  against pinned upstream docs before implementation.
