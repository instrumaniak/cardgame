# T041: Web card visual parity (hero + board cards)

## Status: done
## Phase: 6
## Critical: false

## Goal

Make the hero card and board cards match the offline web build
(`../forward-game-offline`) visually, per user-supplied side-by-side
screenshots (web home hero vs port home hero; web board row vs port board
row). Root causes found by comparing the web CSS/JS against the port:

- Hero/monster sprites were drawn from a hardcoded 80x112 atlas rect,
  ignoring the per-hero/per-monster rects in the JSON data and the web
  CSS transforms (translate/scale/flip) — heroes appeared cropped/zoomed.
- Board cards used flat type-colour fills, fit-scaled illustrations,
  top-left 12px white names, and bottom-centre raw values. The web uses
  a cream card with a 5% right-half type tint, parchment deco, icons at
  scale(2) / monsters at scale(1) with per-monster transforms clipped to
  an inset box, PearSoda names centred below the icon, and a top-left
  value badge showing the modifier-adjusted value with an up/down arrow.

Decisions (user, 2026-12-10): full parity in one change; keep the T040
portrait card sizes (148x194 board / 160x210 home) and scale all web
128x168 metrics by card-width/128; include modifier badges.

## Depends On

- T038 — web game parity (original card/hero specs)
- T040 — portrait layout (card sizes and layout kept unchanged)

## Files

- `src/core/sprite_transforms.h` (new) — web CSS illustration transforms
  for 8 heroes + 50 monster overrides (abyss-11 shares abyss-12's rule).
- `src/core/sprite_rects.h` — `SpriteRects::Cards` 32x32 rects for
  chest/golden-chest/biomes/end (web CSS pinned, no data-file entries).
- `src/core/types.h`, `src/data/game_data.h` — `Hero/HeroData` gain
  `spriteW/H`; `Card` gains `visualSlug` (`<biome>-<sourceValue>`).
- `src/data/game_data.cpp` — hero loader stores sprite w/h (now required);
  `getMonster` sets `visualSlug`; `enrichBoard` copies it and fills
  place/biome/end sprite rects.
- `src/logic/items.{h,cpp}` — pure `getGoldCardMultiplier` +
  `getCardDisplayValue` mirroring resolve math (unit-tested).
- `src/render/card_draw.{h,cpp}` — web layer stack (bg/tint, deco, frame,
  transformed clipped illustration, biome-frame overlay, wrapped
  PearSoda name, effective-value badge + modifier arrow). `drawCard`
  gains the inventory for badge computation.
- `src/render/hero_draw.{h,cpp}` — shared `drawHeroCardFront` (bg,
  transformed illustration, frame, heart + red current / grey max HP,
  shield glyph + number) used by board hero, home grid, drop slot, drag.
- `src/render/menu_draw.cpp` — grid/drop/drag delegate to the shared hero
  front; placeholder drop slot uses no-value deco; name removed from cards.
- `src/screens/home_screen.cpp` — copies hero sprite w/h; selected hero
  name/description shown below the grid (web `.hero-description`), hint
  text retained when nothing is selected.
- `src/screens/game_screen.cpp` — passes inventory to dying/attacking
  `drawCard` calls.
- `src/core/{constants,colors,res_keys,typography.*,resource.cpp}` —
  invented hero offsets removed; `GoldTint`/`CardText`/`SmallStatGray`
  colours; deco/biome-frame/shield-stat texture keys; `CardName`
  PearSoda style; `shield-stat.png` (web shield-glyph data-URI extracted
  to an asset) added to the Android texture manifest.
- `assets/data/cards.json` — shield/heal/gold display names aligned to
  web data by slug (`Coin`/`Coins`, sentence case).
- `schemas/heroes.schema.json` — sprite `w`/`h` now required.
- `specs/raylib-cpp/03-ui-systems.md`, `specs/game/10-ui-screens.md` —
  card-layout spec corrected to the web layer stack.

## Acceptance Criteria

- [x] Home grid heroes show the full-body flipped art (no 80x112 crop) with
      heart + red current / grey max HP; selected hero name/description
      appear below the grid; locked heroes fade under the unlock overlay.
- [x] Board value cards show cream bg + type tint + deco + framed icon at
      web scale, PearSoda name centred below the icon, effective value in
      the top-left badge with modifier arrow when items modify it.
- [x] Monsters render with per-monster web transforms (clipped), no name;
      item/drop/place/biome/end cards show their icons and deco variants.
- [x] `make test`, format-check, default + tools builds, `check-data`,
      `check-assets`, `check-shipping` pass; headless screenshots of home
      and a staged board row match the web reference side-by-side.
- [x] No logic/layout changes: portrait sizes, hit-testing, resolve math,
      and persistence untouched.

## Notes

- Implementation tracked here while in flight (2026-12-10); see final
  verification evidence appended on completion.

## Implementation Notes (2026-12-10, completion)

- Web metrics were extracted mechanically from
  `../forward-game-offline/css/app.6c305730.css` + JS card/hero templates
  (generator script parsed the compiled CSS; no hand transcription).
  `sprite_transforms.h` carries 8 hero + 50 monster transforms
  (abyss-11 shares abyss-12's comma rule in the CSS).
- Transform math correction found via a headless render of the actual web
  build: CSS `left/top:50%` anchors the box *corner* at the container
  centre, so the displayed-centre offset is `(0.5 + translate) * sprite
  size`, not `translate * size`. Verified against a Chrome headless
  screenshot of the web home screen (flame visible at top, mid-thigh crop).
  Negative source width in `DrawTexturePro` flips horizontally as needed.
- Display-value helper mirrors existing resolve math exactly, including
  gold: one amethyst doubles the payout once (consumed), so display is
  `value + (hasAmethyst ? value : 0)` even if stacked in debug scenarios.
- `shield-stat.png` is the web shield glyph decoded from the CSS data-URI
  (18x18, #616161). It follows the existing binaries convention: on disk,
  in the Android manifest + `ASSETS.md` freeze, but under the ignored
  `assets/img/` tree — `git add -f` it together with the other binaries
  when that pending T039 decision is made. Hero shield stat is drawn
  icon-then-number (web overlays the number on the glyph).
- Home screen: in-card hero name removed (web has none); selected hero
  name/description now render below the grid (web `.hero-description`),
  with the T040 hint retained when nothing is selected. Unlocked grid
  heroes now always show HP (web hero component); T040 portrait sizes,
  hit-testing (cards unchanged), and the tap/drag flow are untouched.
- Verification (2026-12-10): `make test` 156 cases / 4,213 assertions
  PASS; format-check clean; default build warning-free; tools build
  PASS; `check-data`/`check-assets`/`check-shipping` PASS (desktop +
  arm64 lib); `make sim` smoke PASS; Android arm64 lib + APK build PASS
  (`shield-stat.png` present in APK). Headless Xvfb captures (lab build +
  `CARDGAME_SCENARIO_FILE` staged board): home grid, selected/drop-filled
  state, and a staged 3-row board (gold 12↑, shield 2↑, heal 3↑ badges;
  monster/item/place row; biome/end/monster row; hero 15/15 + shield 10)
  visually match the web reference side-by-side.
- Known residual deviations (accepted): card sizes stay T040 portrait
  (metrics scaled, not literal 128x168); web's random ±1° card rotation
  and hit/die/loot animations are not reproduced; scenario-injected
  monsters without enrichment get the default monster transform.
