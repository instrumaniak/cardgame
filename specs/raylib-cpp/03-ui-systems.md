# spec: raylib-ui-systems

## Goal
Implement all drawing functions: HOME screen (hero selection), GAME screen (board + hero card + inventory strip + map rail + HUD), WIN and LOSE overlays. Each screen's draw() uses the ResourceManager and Layout to render correctly at any window size.

## Requirements
1. HOME screen: title, hero selection grid, gold display; drag/tap hero onto the drop card to start (no start button)
2. GAME screen: board grid with fog, hero card with HP/shield, HUD, inventory icons (bottom strip), map rail
3. Card rendering: correct frame color/sprite per type, face-up/down states
4. WIN/LOSE screens: title, stats (gold earned, total cards), action buttons
5. All drawing uses BeginTextureMode(renderTexture) at 540x960 portrait (T040; was 960x540 landscape), then DrawTexturePro to window
6. Button hit-testing uses virtual mouse coordinates
7. Hero HP/shield drawn on the hero card (portrait, T040; formerly a side-panel health bar)

## Constraints
- Drawing functions take ResourceManager by const ref for texture/sound access
- No game logic in render files — drawing only
- Card sprites come from cards.png atlas, sliced by src rect
- Frame overlays are separate PNGs drawn on top of card sprite
- Fog rows show card-back.png with dark overlay
- All public APIs must be inside `game::render::` namespace
- Button struct is defined in `core/types.h` (inside `game::` namespace)

## Typography

All text rendering goes through a centralized typography system. No raw `DrawText()` or `DrawTextEx()` calls in render code — use `render::drawText()` and `render::measureText()` instead. This matches the original game's CSS where fonts and sizes are defined once and inherited.

### Font Assignment (T047 single family, SIL OFL 1.1 subsetted statics)

| Font | Role | Source |
|------|------|--------|
| Alegreya Regular | Body/reading text | `assets/fonts/Alegreya-Regular.ttf` |
| Alegreya Bold | Titles, headings, card names/stats, labels | `assets/fonts/Alegreya-Bold.ttf` |

Atlas sizes are supersampled (Regular 64px, Bold 128px) with mipmaps +
trilinear filtering so small text stays sharp when minified.

### Text Styles

| TextStyle | Font | Size | Use Cases |
|-----------|------|------|-----------|
| `Title` | Alegreya Bold | 64px | End-game titles ("Victory!", "Defeat") |
| `HomeTitle` | Alegreya Bold | 36px | Home screen title |
| `Heading` | Alegreya Bold | 24px | Subtitles, section headers, unlock button text |
| `Body` | Alegreya Regular | 18px | Default text, descriptions, hero name, tooltips |
| `CardStat` | Alegreya Bold | 32px | Card values (HP, shield, damage), hero stats |
| `CardName` | Alegreya Bold | 18px | Board card names (T041) |
| `Label` | Alegreya Bold | 14px | Small UI text, inventory labels, effect text |

### API

```cpp
// src/core/typography.h
#pragma once
#include "core/resource.h"
#include "raylib.h"

namespace game::render {

enum class TextStyle {
  Title,     // Alegreya Bold 64px — end-game titles
  HomeTitle, // Alegreya Bold 36px — home screen title
  Heading,   // Alegreya Bold 24px — subtitles, section headers
  Body,      // Alegreya Regular 18px — default text
  CardStat,  // Alegreya Bold 32px — card values, hero stats
  CardName,  // Alegreya Bold 18px — board card names (T041)
  Label,     // Alegreya Bold 14px — small UI text
};

void drawText(const ResourceManager& res, TextStyle style,
              const char* text, float x, float y, Color color);

Vector2 measureText(const ResourceManager& res, TextStyle style,
                    const char* text);

} // namespace game::render
```

### Usage Pattern

```cpp
// WRONG — raw DrawText with magic numbers:
DrawText(hero.name.c_str(), x, y, 20, WHITE);
DrawText("Inventory", x, y, 12, WHITE);

// CORRECT — typed, consistent:
render::drawText(res, TextStyle::Body, hero.name.c_str(), x, y, WHITE);
render::drawText(res, TextStyle::Label, "Inventory", x, y, WHITE);
```

### Text Outline (for card stats)

Card stat numbers use an 8-directional outline effect for legibility over varied card backgrounds. This matches the original game's CSS text-shadow on `.card .card-front .value` (8-directional parchment outline in `#f4e3cb`). Implement as a separate `drawTextOutlined()` function or handled internally by `drawText()` when style is `CardStat`.

## Card Rendering

```cpp
// src/render/card_draw.h
#pragma once
#include "core/types.h"
#include "core/resource.h"

namespace game::render {

void drawCard(const ResourceManager& res, const Card& card,
              float x, float y, float w, float h, bool revealed);
void drawCardBack(const ResourceManager& res, float x, float y, float w, float h);

} // namespace game::render
```

### Card Layout (per slot, T041 web-parity layer stack)

Mirrors the web `.card-front` DOM order at a 128x168 base, scaled by
card width (board cards 148x194): cream bg inset 2px (dark for
item/drop, #f3d19f for place) with a 5%-opacity right-half type tint for
valued types; parchment deco (`card-bg-deco` valued,
`card-bg-deco-no-value` item/drop/biome/end, `...-dark` place); type
frame PNG; illustration from cards.png clipped to the inset-3px box
using the web CSS transform for that card (icons scale 2 centred,
monsters scale 1 with per-monster overrides in
`core/sprite_transforms.h`, biome/end get the inner biome-frame);
Alegreya name centred below the icon (none for monster/end); and the
top-left value badge (34x32) showing the modifier-adjusted value
(`logic::getCardDisplayValue`) with a cream-backed up/down arrow when
an item modifies it. Face-down: dark rounded card with the centred
card-back motif. Hero cards (home grid/drop/drag/on-board) share one
`drawHeroCardFront`: bg, per-hero transformed illustration, hero frame,
heart + red current / grey max HP and shield readout.

### Frame Colors

| Type    | Frame            | BG Color  |
|---------|------------------|-----------|
| Monster | card-frame-purple | #53428d  |
| Heal    | card-frame-red    | #d94743  |
| Shield  | card-frame-gray   | #616161  |
| Gold    | card-frame-yellow | #fbc02d  |
| Item    | hero-frame        | dark      |
| Drop    | hero-frame        | dark      |
| Place   | chest-frame       | #f3d19f  |
| Biome   | hero-frame        | dark      |
| EndCard | light-frame       | gold glow |

## Board Drawing

```cpp
// src/render/board_draw.h
#pragma once
#include <vector>
#include "core/types.h"
#include "core/resource.h"

namespace game::render {

void drawBoard(const ResourceManager& res, const std::vector<std::vector<CardSlot>>& board,
               int currentRow, float x, float y,
               const std::vector<Card>& items);

} // namespace game::render
```

### Board Layout

- Centered in the right ~70% of the screen
- Each row: 3 card slots equally spaced
- Row height: ~120 virtual pixels
- Fog rule (spec/game/08):
  - `currentRow` and below: revealed (card face visible)
  - `currentRow + 1` to `currentRow + 1 + nbRowsHidden`: show card-back
  - Below that: not drawn (black)
  - Active row (where hero is dropping): highlight glow
- Chest sub-locations: draw as overlays with "chest" header

## Hero Card + Inventory Strip (portrait, T040 — replaces the old left panel)

```cpp
// src/render/hero_panel.h (filename kept)
#pragma once
#include "core/types.h"
#include "core/resource.h"

namespace game::render {

void drawInventoryIcons(const ResourceManager& res,
                        const std::vector<Card>& items, float x, float y);

} // namespace game::render
```

### Game Screen Layout (540x960 portrait)

- Board: 3 columns x up to 3 visible rows above the hero (148x194 cards)
- Hero card at the bottom (column follows play), with HP (`heart cur/max`)
  and `Shield: N` text on the card; no hero name / gold readout in-game
- Inventory: icon-only strip (34px boxes, first 4 + `+N` badge) in the
  reserved strip below the hero
- Map rail (T042): slim right-edge rail with one equal segment per board
  row (row 0 at the bottom); gold for active + next two rows, past rows
  at 25% opacity, per-row type icons under the web rules, player
  triangle on the active segment; visible only with the map item in the
  main location. No row numbers.
- HUD: single top line — Level left, biome centered, gold right

## HUD Drawing

```cpp
// src/render/hud_draw.h
#pragma once
#include <vector>
#include "core/types.h"
#include "core/resource.h"

namespace game::render {

void drawHud(const ResourceManager& res, int level, int goldEarned,
             const std::vector<VisualEffect>& effects, float dt);

} // namespace game::render
```

### HUD Elements

- Level indicator: top-left "Level X"
- Gold earned this run: top-right
- Screen shake: offset all draw calls by random(-intensity, +intensity) for duration

## Menu Drawing (HOME Screen)

```cpp
// src/render/menu_draw.h
#pragma once
#include <vector>
#include "core/types.h"
#include "core/resource.h"

namespace game::render {

void drawTitle(const ResourceManager& res, float screenWidth);
void drawHeroGrid(const ResourceManager& res, const std::vector<Hero>& heroes,
                  const Account& account, float x, float y,
                  int selectedIndex);
void drawGoldDisplay(const ResourceManager& res, int gold);

} // namespace game::render
```

### HOME Screen Layout

- Title "Drop the Volunteer" centered, big (logo image or Alegreya HomeTitle style)
- 4 hero cards (account roster) in 2 rows × 2 columns grid
  - Each shows hero art, name inside the card bottom, stats (HP, shield)
  - Locked heroes show lock icon + cost
  - Selected hero gets highlight border
- Gold display: top-right coin icon + amount
- No start button: drag a hero onto the drop card, or tap hero then tap drop card, to start
- Locked hero click → prompt unlock (if enough gold)

## Input & Interaction (Game Screen)

### Hero Drag-and-Drop

The player interacts with the board by dragging the hero card onto a board slot. This replaces click-to-play with a spatial drag mechanic.

- Hero card is rendered on the board at the current row/column
- Player presses mouse on the hero, drags it toward a board slot, releases to play
- Drop validity: slot has a card, same row as hero, column distance <= 1
- Visual feedback:
  - **Ready (idle)**: green glow around the hero card
  - **Dragging**: hero scales to 1.25x, follows mouse cursor, elevated z-index
  - **Hover valid target**: orange overlay (`rgba(232,143,40,0.25)`) on the slot
  - **Invalid drop**: hero snaps back to original position
- On successful drop:
  - Hero snaps above the played card (offset by column: left/center/right)
  - Played card fades out (death animation, ~0.55s)
  - Card effect resolves via `logic::playCard()`
  - If monster in next row at same column: monster attack animation (~0.96s)

> **T044 animation pass** (web-faithful choreography): drop acceptance
> is overlap-based (>=30% of the dragged hero over the slot, like
> interact.js `overlap:.3`) instead of centre-in-rect; releases tween
> over 0.5s with `easeOutQuart` (CSS cubic-bezier(.165,.84,.44,1)) —
> onto the played slot on success, back to rest on invalid drops.
> Turns run through an explicit phase machine (snap → monster
> wait/lunge with bubble → loot pop → row scroll-down → ready) over a
> captured pre-play board snapshot; the passive monster's HP/shield
> readout is deferred until the lunge lands, with hit-bounce/strip
> feedback. Board generations deal in (staggered cascade) under a
> level banner that locks input for 1.5s, and screen switches fade
> out/in (0.5s) via ScreenManager. Home starts are drag-only.
- Screen protection blocks input during HeroDrop/MonsterAttack transitions

### Hero Board Position

```
heroCenterX = BOARD_X + currentCol * (CARD_WIDTH + CARD_GAP) + CARD_WIDTH / 2
heroCenterY = BOARD_Y + CARD_HEIGHT / 2
```

After drop, snap offsets:
- Column 0: `translateX = -(CARD_WIDTH + 8)`
- Column 1: `translateX = 0`
- Column 2: `translateX = CARD_WIDTH + 8`
- All columns: `translateY = -(CARD_HEIGHT + 8)`

## WIN/LOSE Screens (drawn as overlays in game_screen::draw)

```cpp
// src/render/overlay.h
#pragma once
#include "core/resource.h"
#include "core/types.h"

#include <string>

namespace game::render {

void drawWinOverlay(const ResourceManager& res, const std::string& heroName,
                    int goldEarned, int totalGold, int score,
                    Button& primaryBtn, Button& mainMenuBtn,
                    float screenWidth, float screenHeight);
void drawLoseOverlay(const ResourceManager& res, const std::string& heroName,
                     int goldEarned, int totalGold, int score,
                     Button& primaryBtn, Button& mainMenuBtn,
                     float screenWidth, float screenHeight);

} // namespace game::render
```

### WIN Screen

- Semi-transparent dark overlay over game screen
- "Victory!" title (large, gold, TextStyle::Title)
- Stats: Hero name, Gold earned, Total gold, Score
- "Play Again" button → new game (same hero)
- "Main Menu" button → HOME screen

### LOSE Screen

- Same layout as WIN
- "Defeat" title (large, red, TextStyle::Title)
- Gold earned shown as half
- "Try Again" button → new game (same hero)
- "Main Menu" button → HOME screen

## Screen Drawing Flow

```
Screen::draw() for each screen:

HomeScreen::draw():
    BeginTextureMode(renderTexture)
        ClearBackground(darkBlue)
        render::drawTitle()
        render::drawHeroGrid()
        render::drawGoldDisplay()
    EndTextureMode()
    DrawTexturePro(renderTexture.texture, dstRect, white)

GameScreen::draw():
    BeginTextureMode(renderTexture)
        ClearBackground(darkBg)
        render::drawBoard()
        render::drawMap()
        render::drawHeroOnBoard()
        render::drawInventoryIcons()
        render::drawHud()
        // Win/Lose overlay if status == Win/Lose
        if status == Win: render::drawWinOverlay()
        if status == Lose: render::drawLoseOverlay()
    EndTextureMode()
    DrawTexturePro(...)
```

## Acceptance Criteria
- [ ] All render functions are inside `game::render::` namespace
- [ ] HOME screen renders title, hero grid (4 account heroes, 2x2), gold; drag/tap-drop starts a run
- [ ] Hero grid shows locked state (lock icon + cost for locked heroes)
- [ ] GAME screen renders board with correct card face-down/face-up by fog rules
- [ ] Card frames match type-to-color mapping
- [ ] Hero card shows HP/shield text (portrait layout, T040)
- [ ] Inventory shows item icons
- [ ] WIN overlay shows full gold; LOSE shows half gold
- [ ] Buttons respond to virtual mouse clicks
- [ ] All rendering is inside BeginTextureMode/EndTextureMode pair
- [ ] Screen shake offsets draw calls correctly
