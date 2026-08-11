# T035: Drag-and-Drop Hero Interaction

## Status: done
## Phase: 6
## Critical: yes

## Goal
Replace click-to-play with drag-and-drop on both screens: home screen (drag hero to drop slot to start game) and game screen (drag hero onto board slot to play it), with full visual feedback (glow, scale, drop highlight, snap animation, card death, monster attack).

## Depends On
- T024 (Game Screen)
- T028 (Animation System)
- T027 (Sound Integration)
- T034 (Visual Fixes)

## Spec References
- `game/07-turn-flow.md` → "Player drops hero onto a slot (drag-and-drop)"
- `game/10-ui-screens.md` → status transitions, hero-drop state
- `raylib-cpp/03-ui-systems.md` → board layout, card rendering, input & interaction
- `raylib-cpp/01-architecture.md` → virtual coordinate system, Layout

## Files to Create/Modify
- `src/input/input.h` (extend with drag state)
- `src/input/input.cpp` (extend with drag tracking)
- `src/core/entities.h` (add hero board position, drag fields to GameState)
- `src/screens/game_screen.h` (add drag state members)
- `src/screens/game_screen.cpp` (rewrite input handling, add hero-on-board render)
- `src/screens/home_screen.h` (add drag state members)
- `src/screens/home_screen.cpp` (rewrite hero selection as drag-to-slot)
- `src/render/board_draw.h` (add hero draw parameter)
- `src/render/board_draw.cpp` (draw hero on board at correct position, drop highlight)
- `src/render/menu_draw.h` (extend drawDropCard with hero/drag params)
- `src/render/menu_draw.cpp` (draw placed hero in slot, drag-hover highlight, floating card)
- `src/render/hero_draw.h` (NEW — hero card drawing on board)
- `src/render/hero_draw.cpp` (NEW — hero card with glow/scale/drag rendering)
- `src/core/constants.h` (hero card dimensions, drag scale, snap offsets)

## Implementation Steps

### 1. Extend input tracking
Add to `src/input/input.h`:
```cpp
struct DragState {
  bool active = false;
  Vector2 offset = {0, 0};       // offset from hero center to mouse
  Vector2 position = {0, 0};     // current hero screen position during drag
  int hoveredCol = -1;           // column of slot being hovered (-1 = none)
  bool hoverValid = false;       // is current hover a valid drop?
};

Vector2 virtualMousePosition(const Layout& layout);
DragState& getDragState();
void handleGlobalInput();
```

Track drag state in a file-static `DragState` inside `input.cpp`.

### 2. Compute hero board position
Add constants to `src/core/constants.h`:
```cpp
constexpr float HERO_DRAG_SCALE = 1.25f;
constexpr float HERO_SNAP_OFFSET_Y = -(CARD_HEIGHT + 8.0f);
constexpr float HERO_SNAP_OFFSET_LEFT = -(CARD_WIDTH + 8.0f);
constexpr float HERO_SNAP_OFFSET_RIGHT = (CARD_WIDTH + 8.0f);
```

Hero board position formula (in `game_screen.cpp`):
```
heroCenterX = BOARD_X + currentCol * (CARD_WIDTH + CARD_GAP) + CARD_WIDTH / 2
heroCenterY = BOARD_Y + CARD_HEIGHT / 2   // row 0, offset by currentRow scroll
```

After drop, hero snaps above the card:
- Column 0: `translateX = HERO_SNAP_OFFSET_LEFT`
- Column 1: `translateX = 0`
- Column 2: `translateX = HERO_SNAP_OFFSET_RIGHT`
- All: `translateY = HERO_SNAP_OFFSET_Y`

### 3. Rewrite input handling in GameScreen::update()
Replace `handleClick()` with drag-based input in the `Ready` case:

**Mouse down:**
- Check if mouse is within hero card bounds on the board
- If yes: start drag, compute offset from mouse to hero center
- Play `Sfx::DealCard`

**Mouse held (dragging):**
- Update `_dragPosition` = mouse + offset
- Compute which slot the hero center overlaps (iterate visible rows/cols)
- Validate: slot has card, same row, column distance <= 1
- Set `_hoveredCol` and `_hoverValid`

**Mouse up:**
- If `_hoverValid`: call `logic::playCard()`, set `_isDelaying = true` with death animation duration
- If not valid: snap hero back to original position
- Reset drag state

### 4. Draw hero on board
New files `src/render/hero_draw.h` and `src/render/hero_draw.cpp`:
```cpp
namespace game::render {
void drawHeroOnBoard(const ResourceManager& res, const Hero& hero,
                     float x, float y, float scale, bool isReady, bool isDragging);
}
```
- When `isReady`: draw green glow (`Fade(Colors::ReadyGreen, 0.5)`) around card
- When `isDragging`: draw with `scale = HERO_DRAG_SCALE`, shadow offset `({8, 8})`
- Hero art from `cards.png` atlas using `hero.spriteX/spriteY`
- Frame overlay using `hero-frame.png`

### 5. Draw drop highlight on board
In `board_draw.cpp`, accept an optional `hoveredCol` parameter. When a valid hover is active:
- Draw orange overlay on the hovered slot: `Fade({232, 143, 40, 255}, 0.25)`
- Matches original CSS `.slot .card-wrap.dropping`

### 6. Card death animation
When `playCard()` returns true and status is HeroDrop:
- The played card fades out (opacity 1 → 0) over 0.55s
- Use `AnimState` from T028 if available, otherwise a simple float timer in GameScreen
- Render the fading card in `board_draw.cpp` (pass opacity to `drawCard`)

### 7. Monster attack animation
When status is MonsterAttack:
- The monster card at `board[currentRow+1][currentCol]` animates:
  - Translate down 85% of card height
  - Scale to 1.2x
  - Hold 0.5s
  - Fade out to 0
- Duration: 0.96s total with 0.75s initial delay
- Use `AnimState` from T028 if available

### 8. Screen protection during transitions
Use `_isDelaying` / `_delayTimer` (already in GameScreen):
- `HeroDrop`: set timer to 0.55s (card death duration)
- `MonsterAttack`: set timer to 0.96s (attack animation duration)
- During delay, block all input (no drag start, no button clicks)

### 9. Sound triggers
Wire via T027's `playSfx()`:
- `Sfx::DealCard` on drag start
- `Sfx::DealCard` on successful drop
- `Sfx::Hit` when monster attack begins

### 10. Hero snap animation
After successful drop, animate hero from drag position to snap-above-card position:
- Lerp over ~0.2s using easing from T028
- If AnimState unavailable, simple float lerp in GameScreen

### 11. Home screen drag state
Add to `src/screens/home_screen.h`:
```cpp
bool _dragging = false;
Vector2 _dragOffset = {0, 0};
Vector2 _dragPosition = {0, 0};
int _dragSourceIndex = -1;
```

### 12. Home screen input handling
Replace `handleClick()` with drag-based in `home_screen.cpp`:
- **Mouse-down** on unlocked hero card → start drag, store source index
- **Mouse-held** → update `_dragPosition`, check collision with drop slot rect
- **Mouse-up** over drop slot → start the game immediately: set `_selectedIndex`, then `setSelectedHero(ScreenID::Game, hero)` + `switchTo(ScreenID::Game)`
- **Mouse-up** elsewhere → cancel drag
- Keep start button click as-is (requires `_selectedIndex >= 0`)

### 13. Home screen rendering
Extend `drawDropCard()` in `menu_draw.h/cpp`:
- Accept `selectedIndex` + `Hero` to show placed hero art in slot
- Accept `isDragHover` for orange highlight when dragging over slot
- During drag, draw floating hero card at `_dragPosition` with `HERO_DRAG_SCALE`
- Dim source card in grid while dragging

### 14. Home screen sound
Wire via T027's `playSfx()`:
- `Sfx::DealCard` on drag start
- `Sfx::DealCard` on successful drop into slot

## Constraints
- All hit testing uses virtual coordinates via `Layout::screenToVirtual()`
- Do not change gameplay logic in `turn_flow.cpp` — only input mechanism changes
- Reuse existing assets (hero art from cards.png, hero-frame.png)
- Preserve the centralized typography system
- Follow `specs/raylib-cpp/05-coding-style.md`
- `game::render::` namespace for draw functions, `game::` for GameScreen
- Logic layer has zero raylib includes

## Acceptance Criteria
- [x] Hero can be dragged from its position onto a valid board slot
- [x] Green glow appears on hero when status is Ready (idle, waiting for drag)
- [x] During drag, hero scales to 1.25x and follows mouse cursor
- [x] Valid drop target shows orange highlight overlay on the slot
- [x] Invalid drop snaps hero back to original position
- [x] On successful drop, hero snaps above the played card
- [x] Played card fades out (death animation ~0.55s)
- [x] Monster attack animates the monster card bouncing down (~0.96s)
- [x] Input blocked during HeroDrop/MonsterAttack transitions
- [x] Sound effects play on drag start, drop, and monster attack
- [x] Validation rules unchanged: same row, adjacent column, slot not consumed
- [x] Virtual coordinate hit testing works correctly with letterbox scaling
- [x] Board scrolls correctly (only 3 rows visible, current row at top)
- [x] Hero can be dragged from grid to drop slot on home screen
- [x] Drop slot highlights when hero card hovers over it
- [x] Dropping a hero on the slot starts the game immediately with that hero
- [x] Hero art appears in drop slot after successful drop
- [x] Dragging a different hero replaces the one in the slot
- [x] Start button launches game when hero is in slot
- [x] Click-to-select still works as fallback

## Notes
- The original uses interact.js for drag/drop; we replicate with raw raylib mouse events
- The hero card on the board is a new visual element — currently hero is only in the left panel
- T028 (Animation System) provides AnimState and easing functions — use them if available
- T027 (Sound Integration) provides playSfx() — wire into drag/drop/attack events
- The hero's vertical position is fixed relative to the current row; the board scrolls by offsetting row Y positions
- The `handleClick()` method should be removed or replaced by the drag-based input system
- Home screen drag is simpler than game screen (single rectangular target, no snap animation)
- Reuse `HERO_DRAG_SCALE` constant from game screen
- The drop slot position is computed from `MENU_BAR_H + 60.0f`
- Dropping a hero onto the drop slot launches the game immediately (per user request); the Start button remains a secondary path for click-to-select
- Post-review fixes (uncommitted): snap target is now the hero's resting slot center (`heroBoardX() + CARD_WIDTH/2`); `HERO_SNAP_OFFSET_*` constants removed. Snap runs concurrently inside the `_isDelaying` block so the hero doesn't sit frozen before snapping. The card-death fade now renders the played card (captured before `playCard`) at the top row instead of fading the hero. Monster attack renders the monster sprite (captured before `playCard`, since `checkMonsterPlay` replaces it with loot) instead of a white rectangle. Game-screen drag positions are center-based to match home screen and `DragState`. Home drop-slot highlight draws last so it stays visible.
