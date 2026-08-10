# T034: Visual Fixes

## Status: done
## Phase: 6
## Critical: yes

## Goal
Make the raylib desktop version visually faithful to the original offline web build, with the home screen as the primary target and shared UI polish as the secondary target.

## Depends On
- T021 (Menu Rendering)
- T022 (Win/Lose Overlays)
- T023 (Home Screen)
- T024 (Game Screen)
- T033 (Typography)

## Spec References
- `raylib-cpp/03-ui-systems.md` → Typography, Menu Drawing, Hero Panel, HUD Drawing, Win/Lose Screens
- `raylib-cpp/04-build-test.md` → polish and verification expectations
- `raylib-cpp/01-architecture.md` → layout and screen rendering constraints

## Files to Create/Modify
- `src/screens/home_screen.cpp`
- `src/render/menu_draw.cpp`
- `src/render/hero_panel.cpp`
- `src/render/hud_draw.cpp`
- `src/render/overlay.cpp`
- `src/render/card_draw.cpp`
- `src/render/board_draw.cpp`
- `src/core/constants.h`
- `src/core/colors.h`
- `src/core/typography.cpp`
- `src/core/typography.h` if any style additions are needed

## Implementation Steps
1. Rebuild the home screen around the original web composition, not the current simplified rewrite.
2. Match the original home layout:
   - full-screen dark brown background (`#2b2a24`)
   - 40px top menu bar (`#272620`)
   - centered content block roughly 576px wide
   - title centered near the top, PearSoda font, dark text (`#2b2a24`), ~32px
   - subtitle directly under the title, Zepto-Regular, ~16px
   - centered drop card with decorative frame (144x184)
   - 2x4 hero grid below the drop card
   - centered start button below the grid (gold `#d2b995` bg, dark `#2b2a24` text)
   - gold/language indicators in the top bar
3. Replace the current home hero tiles with the original visual treatment:
   - 128x168 card size for the home hero tiles
   - hero-frame overlay (`hero-frame.png`)
   - atlas-sliced hero art from `cards.png`
   - locked heroes dimmed with an overlay (opacity 0.25)
   - unlock copy centered over locked cards
   - cost rendered beneath the lock copy
   - selected hero border/highlight
   - drop card: centered 144x184 with decorative frame, pulse animation (scale 1.0→0.9 alternate, ~1.5s)
4. Use the original web font roles and sizing instead of generic desktop defaults:
   - PearSoda for the title and decorative hero/card text
   - Zepto-Regular for UI/body text
   - keep the home title, subtitle, unlock text, and button text visually close to the web build
   - add 8-directional text outline on CardStat values for legibility over card backgrounds
5. Align shared render colors and spacing with the original palette. Add named constants to `colors.h`:
   - `MenuBg` (`#272620`) — menu bar background
   - `HomeBg` (`#2b2a24`) — home screen full background
   - `BodyGold` (`#d2b995`) — primary gold/border/text color (replaces current `#fbc02d` mismatch)
   - `ButtonGold` (`#d2b995`) — start/overlay button background
   - `ButtonTextColor` (`#2b2a24`) — button text color (not WHITE)
   - `CardFront` (`#f4e3cb`) — card front background cream
   - `UnlockOverlay` (`rgba(43,42,36,0.75)`) — locked hero dim overlay
   - `DescriptionText` (`#817056`) — description/body brown text
   - Normalize gold color everywhere: replace raylib `GOLD` in `hud_draw.cpp`, fix `#ffd700` highlight in `menu_draw.cpp`
   - Normalize red: replace raylib `RED` in `overlay.cpp` with a named constant
   - Remove duplicate green button constants from `menu_draw.cpp` and `overlay.cpp`
6. Audit the other shared UI draws for drift and normalize their spacing and framing:
   - hero panel card art placement and hero-frame overlay
   - health/shield/gold text positions and colors
   - HUD text sizes, top-edge spacing, and gold color consistency
   - win/lose overlay title and button sizing (match original: 64px title, 24px buttons, gold/red)
   - card frame rendering in `card_draw.cpp` — verify frame-to-card-size works at 128x168
   - board row gap and spacing in `board_draw.cpp`
7. Keep hit testing and rendering in virtual coordinates only; the layout system must still letterbox to the window correctly.

## Constraints
- Do not change gameplay logic unless a visual change strictly depends on it
- Reuse the existing assets under `assets/` and the current atlas/frame textures
- Preserve the centralized typography system
- Do not introduce a new UI framework or a second rendering path
- Keep all mouse interaction based on the existing `Layout` virtual coordinate conversion

## Acceptance Criteria
- [x] Home screen visually matches the offline web home screen at 960x540
- [x] Home screen composition includes the top bar, centered title/subtitle, drop card, hero grid, and start button
- [x] Locked/unlocked hero states match the original visual hierarchy and emphasis
- [x] Fonts and text sizes no longer look oversized or inconsistent with the original
- [x] Card stat values have visible 8-directional text outline for legibility
- [x] Gold color is consistent across all render files (no raylib GOLD or #ffd700 mismatches)
- [x] HUD, hero panel, and overlays do not look like a different art direction from the home screen
- [x] Window scaling, letterboxing, and click hit testing still work after the UI changes
- [x] The task can be completed without requiring new assets
- [x] Start button click hit-testing is vertically aligned with its visual position
- [x] Home screen title is visible (drawn in gold on dark background)
- [x] Button hover state produces a visible color change

## Notes
- The current desktop build is functionally correct but visually simplified compared to the web version.
- The original web home screen is the reference for proportions and style: centered 576px content, 40px menu strip, 144x184 drop card, and 128x168 hero cards.
- The main risk is fixing only the home screen background/title while leaving the card framing, spacing, and typography inconsistent.
- Gold color drift resolved: `Colors::GoldBg`, `Colors::BodyGold`, `Colors::ButtonGold` all derived from `#d2b995`. Raylib `GOLD` replaced in `hud_draw.cpp`. `#ffd700` highlight removed from `menu_draw.cpp`.
- Green button constants (`#4caf50`) removed from `menu_draw.cpp` and `overlay.cpp`. Buttons now use gold (`ButtonGold` default, `BodyGold` hover) with dark text (`ButtonText`).
- Card stat text has 8-directional outline via `drawTextOutlined()` in the typography system.
- Constant naming: the spec called `ButtonTextColor` but the implementation uses `ButtonText` in `colors.h`.
- Lock overlay opacity: spec said 0.25, implementation uses 0.75 (`UnlockOverlay` alpha 191/255). 0.25 was too transparent to convey locked state; 0.75 provides meaningful dimming while keeping hero art partially visible.
- `recalcLayout()` helper in `HomeScreen` computes button Y-position once, preventing the hit-test vs draw desync found during review.
- Drag-and-drop hero interaction is deferred to T035. T034 handles visual polish only — the click-to-play input mechanism remains unchanged.
- If a rendering decision is not obvious from the existing codebase, follow the web screenshot and the asset set already in `assets/`.
