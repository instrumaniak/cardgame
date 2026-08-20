# T037: UI fixes - home screen

## Goal

Fix the home screen to match the original design screenshot. Key differences: subtitle text, drop slot placeholder, locked card text/currency, top bar layout, card backgrounds, and rounded corners.

## Depends On

(None)

## Phase:

1

## Critical:

false

## Status: done

## Spec References

- `specs/game/` — Game logic specs
- `specs/raylib-cpp/` — C++ implementation specs

## Files to Create/Modify

- `src/core/res_keys.h` — Add `CardBgDecoDark` texture key
- `src/core/sprite_rects.h` — **New file**: Named sprite source rects for `icons.png`
- `src/core/constants.h` — Add `CARD_ROUNDNESS`, `CARD_SEGMENTS`, per-hero sprite offsets
- `src/render/menu_draw.cpp` — All visual changes (subtitle, drop slot, top bar, locked cards, hero grid, rounded corners)
- `src/render/menu_draw.h` — Remove dead `drawGoldDisplay` declaration

## Implementation Steps

1. Add `CardBgDecoDark` key to `src/core/res_keys.h`:
   ```cpp
   inline constexpr std::string_view CardBgDecoDark = "card-bg-deco-no-value-dark";
   ```

2. Create `src/core/sprite_rects.h` with named sprite source rects for `icons.png`:
   ```cpp
   namespace game::SpriteRects::Icons {
     constexpr Rectangle Heart = {32.0f, 0.0f, 16.0f, 16.0f};
     // ... other icons for future use
   }
   ```

3. Move `CARD_ROUNDNESS` and `CARD_SEGMENTS` to `src/core/constants.h`:
   ```cpp
   constexpr float CARD_ROUNDNESS = 0.08f;
   constexpr int CARD_SEGMENTS = 4;
   ```

4. Fix subtitle text (line 50):
   - Change `"A card dungeon crawler"` → `"Into the Abyss"`

5. Fix top bar layout (lines 25-41):
   - Left side: Gold count + heart icon using `SpriteRects::Icons::Heart`
   - Right side: Language toggle `"EN FR"`

6. Fix drop slot placeholder (lines 112-135):
   - Replace full card sprite + hero-frame drawing with `card-bg-deco-no-value-dark.png` texture
   - Draw centered in the drop slot area using `DrawTexturePro`

7. Fix hero card backgrounds (line 174-175):
   - Replace `DrawRectangleRec` with `DrawRectangleRounded`
   - Unlocked cards: `Colors::CardFront` (cream/beige)
   - Locked cards: `Colors::DarkBg`

8. Fix locked card text (lines 219-233):
   - Change `"LOCKED"` → `"Unlock"`
   - Change `"%d G"` → `"%d"` + heart icon using `SpriteRects::Icons::Heart`

9. Add health display on selected hero card:
   - Show "15/15" (currentHP/maxHP) with heart icon
   - Draw centered below the hero sprite

10. Remove dead `drawGoldDisplay` function from `menu_draw.cpp` and declaration from `menu_draw.h`

11. Add per-hero sprite offsets to `src/core/constants.h`:
    ```cpp
    struct HeroSpriteOffset { float xPct, yPct, scale; };
    constexpr HeroSpriteEntry HERO_SPRITE_OFFSETS[] = {
      {"headless-knight", {-0.05f, -0.25f, 1.5f}},
      {"thief",           {-0.30f, -0.25f, 1.5f}},
      // ... etc
    };
    ```

12. Fix hero sprite positioning to use per-hero offsets (scale + offset per hero)

13. Fix health display: draw heart icon BEFORE text (left side), not after

14. Remove hero-frame overlay to fix white corner dots

## Constraints

- Use existing `DrawRectangleRounded` API for rounded corners
- Heart icon uses named constant `SpriteRects::Icons::Heart` from `src/core/sprite_rects.h`
- `card-bg-deco-no-value-dark.png` already loaded by `resource.cpp` as key `"card-bg-deco-no-value-dark"`
- Follow existing code style (2-space indent, K&R braces, PascalCase types)

## Acceptance Criteria

- [x] Subtitle reads "Into the Abyss"
- [x] Drop slot shows corner brackets texture (not full card)
- [x] Top bar shows gold+heart on left, language on right
- [x] Unlocked hero cards have cream/beige background with rounded corners
- [x] Locked cards show "Unlock" text with heart icon and cost
- [x] Health display shows heart icon BEFORE text (♥ 15/15 format)
- [x] Hero sprites use per-hero positioning (matching original game transforms)
- [x] No white corner dots on hero cards (hero-frame overlay removed)
- [x] All cards use `DrawRectangleRounded` for rounded corners
- [x] Dragged hero card shows blank placeholder at original position
- [x] `make test` passes

## Notes

Implemented on 2026-08-17. All acceptance criteria met. Build clean with no warnings, all 118 tests pass.

Refactored on 2026-08-17:
- Created `src/core/sprite_rects.h` with named constants for `icons.png` sprite sheet
- Moved `CARD_ROUNDNESS`/`CARD_SEGMENTS` to `src/core/constants.h`
- Removed dead `drawGoldDisplay` function
- Updated heart icon usages to use `SpriteRects::Icons::Heart`

Fixed on 2026-08-17:
- Dragged hero card now shows blank placeholder at original position (skips drawing entirely)
- Heart icon now drawn BEFORE health text (♥ 15/15 format, matching original)
- Added per-hero sprite offsets in `src/core/constants.h` (matching original CSS transforms)
- Removed hero-frame overlay to fix white corner dots

Fixed on 2026-08-17 (round 2):
- Reduced hero sprite scale factors to 1.0x (were 1.25-1.5x, causing sprites to overflow cards)
- Added `BeginScissorMode`/`EndScissorMode` to clip hero sprites to card bounds
- Moved health display drawing AFTER hero sprite so it's not hidden behind the image
