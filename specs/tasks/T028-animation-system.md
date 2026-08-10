# T028: Animation System

## Status: done
## Phase: 6

## Goal
Easing functions, AnimState, and visual effect animations.

## Depends On
- T003 (types)
- T024 (GameScreen)

## Spec References
- `raylib-cpp/04-build-test.md` → "Animation System" section

## Files to Create/Modify
- `src/anim/easing.h` (NEW)
- `src/anim/anim.cpp` (NEW)
- `src/logic/test_easing.cpp` (NEW)
- `Makefile` (modified - added anim sources)

## Implementation Steps
1. Create easing.h with constexpr lerp, easeInOut, easeOut, bounce in `game::anim::`
2. Implement AnimState::start(), update(), value() methods (AnimState defined in components.h)
3. Implement 6 animations: card flip (0.3s, easeOut, scale Y 0→1), damage flash (0.2s, lerp, red tint), heal sparkle (0.5s, easeOut, particles), gold coin (0.4s, bounce, scale up), fog fade (0.5s, easeInOut, alpha 0→255), screen shake (0.3s, easeOut, random offset)
4. Integrate VisualEffect in game_screen
5. Write unit tests in `test_easing.cpp`: lerp, easeInOut, easeOut, bounce functions

## Constraints
- AnimState methods
- constexpr easing
- `game::anim::` namespace

## Acceptance Criteria
- [x] Easing functions (lerp, easeInOut, easeOut, bounce) implemented and tested
- [x] VisualEffect creation helpers for all 6 animation types
- [x] AnimState correctly tracks time (pre-existing implementation verified)

## Notes
- AnimState methods already implemented in `src/core/components.cpp` (pre-existing)
- `bounce()` implementation in `src/anim/anim.cpp`; constexpr easing in `src/anim/easing.h`
- VisualEffect creation helpers (`createCardFlip`, etc.) are inline in `src/anim/easing.h`
- All easing functions are constexpr except bounce (non-trivial branching)
- Test file placed in `src/logic/test_easing.cpp` following existing test patterns
- This task delivers easing functions + effect creation helpers; rendering integration (update loop, draw calls) is pre-existing in `game_screen.cpp` and `hud_draw.cpp`
