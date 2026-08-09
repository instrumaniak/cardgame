# T027: Sound Integration

## Status: done
## Phase: 6

## Goal
Sound effects triggered at correct game events.

## Depends On
- T004 (ResourceManager)
- T024 (GameScreen)

## Spec References
- `raylib-cpp/04-build-test.md` → "Sound Effects" section

## Files to Create/Modify
- `src/core/sfx.h` — Declares `playSfx(const ResourceManager&, Sfx)`
- `src/core/sfx.cpp` — Implements `playSfx` with static sfxMap, StopSound before PlaySound
- `src/core/types.h` — Added `Sfx soundEffect = Sfx::None;` default initializer in `CardEffect`
- `src/logic/turn_flow.h` — Changed `playCard()` return type from `bool` to `CardEffect`
- `src/logic/turn_flow.cpp` — Updated `playCard()` to capture and return `resolveCard()` result
- `src/logic/card_effects.cpp` — Fixed `resolveHeal()` to return `Sfx::Equip` instead of `Sfx::None`
- `src/screens/game_screen.cpp` — Wired 8 SFX triggers (card play, win, lose, deal-card)
- `src/logic/test_turn_flow.cpp` — Updated tests for `CardEffect` return type, added `Sfx::None` assertions
- `Makefile` — Added `src/core/sfx.cpp` to `SRC`

## Implementation Steps
1. Create `playSfx(const ResourceManager&, Sfx)` function with static sfxMap in `game::` namespace
2. StopSound before PlaySound to prevent overlap
3. Wire triggers: hit.wav on monster attack, shield.wav on shield card, equip.wav on item/heal, deal-card.wav on card flip, chest.wav on chest entry, coins.wav on gold card, lose.wav on lose status, win.wav on win status
4. Test all 8 SFX

## Constraints
- Uses ResourceManager for sound access
- StopSound before PlaySound
- `game::` namespace
- `#pragma once` header guard
- Follow `specs/raylib-cpp/05-coding-style.md`

## Acceptance Criteria
- [ ] All 8 SFX play at correct moments
- [ ] No overlap
- [ ] No audio artifacts

## Notes
- `playCard()` return type changed from `bool` to `CardEffect` so GameScreen can read `effect.soundEffect`
- `CardEffect::soundEffect` default-initialized to `Sfx::None` to prevent invalid clicks from playing `hit.wav`
- `resolveHeal()` returns `Sfx::Equip` (matches original game: heal and shield-gain share equip sound)
- `Sfx::DealCard` triggers when `generateBoard()` is called (cards dealt at start of turn)
- `ResourceManager::loadAll()` loads all `.mp3` files from `assets/audio/` with key = filename without extension
- Audio device already initialized in `main.cpp` before `ResourceManager::loadAll()`
- Build passes, format check passes, 104 tests pass (1156 assertions)
