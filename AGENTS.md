# AGENTS.md — Drop the Volunteer

## Project Overview
Roguelike card-dungeon crawler built with C++17 and raylib.
Player drops a hero through a grid of cards, fighting monsters,
collecting items, and reaching the end card to win.

## AGENT Instructions
- Never directly run the android build on emulators. Android build will be tested on real device. Ask user, if no device present for testing.

## Build Commands
CMake is the real build system (T036); `Makefile` is a thin compatibility
wrapper preserving these commands. Dependencies (raylib 6.0, nlohmann/json
3.11.3, doctest 2.4.8) are pinned FetchContent with verified hashes — no
`vendor/` tree.
- `make` — Release build (CMake/Ninja -> `build/cardgame`)
- `make debug` — Debug build (`build-debug/`)
- `make run` — Build and run
- `make test` — Run unit tests (doctest, `build-test/run_tests`)
- `make format` / `make format-check` — clang-format over `src/**`
- `make check-data` / `make check-assets` — offline JSON/asset validation gates (T039; see `docs/cardgame-lab.md`)
- `make profile` — RelWithDebInfo lab build (`build-profile/`)
- `make sanitize` — ASan/UBSan test run (`build-sanitize/`)
- `make sim` — headless Monte Carlo balance smoke + paired report (`build-debug-tools/balance_sim`)
- `make check-shipping` — fail if lab symbols/strings leak into shipping binaries (desktop + Android libs that exist)
- `make clean` — Remove generated `build*/` + `dist/`
- `./scripts/build-android-apk.sh [arm64-v8a|armeabi-v7a]` — debug-signed
  APK (see `docs/android.md`; needs JDK 17 — on this machine it is
  installed at `~/jdks/jdk-17.0.21.1+2`, set `JAVA_HOME` to it or rely on
  the script's auto-discovery of `~/jdks/jdk-17*`; the system JDK 11 is
  too old. The script also auto-selects the highest installed NDK /
  build-tools / CMake and warns on mismatch with the verified defaults
  in `docs/android.md`)

## Code Style
Follow `specs/raylib-cpp/05-coding-style.md`. Key rules:
- Functions: `camelCase`
- Types/enums: `PascalCase`
- Private members: `_camelCase` (leading underscore)
- 2-space indent, K&R braces
- `#pragma once` for headers
- No exceptions, no RTTI, no raw new/delete
- `enum class` always, PascalCase values

## Namespaces
- `game::` — core types, enums, components, entities
- `game::logic::` — pure game logic (no raylib)
- `game::render::` — drawing functions
- `game::anim::` — easing and animation
- `game::data::` — JSON deserialization

## Directory Structure
```
src/
├── core/       # ScreenManager, ResourceManager, Layout, types, paths/persistence
├── screens/    # Screen implementations
├── logic/      # Pure game logic (zero raylib)
├── render/     # Drawing functions (zero logic)
├── data/       # JSON deserialization
├── anim/       # Easing and animation
├── debug/      # Cardgame Lab (CARDGAME_DEBUG_TOOLS only, desktop)
├── tools/      # Headless balance sim core/CLI (tools builds only)
└── input/      # Input abstraction
android/        # AndroidManifest.xml, NativeLoader.java, res/
scripts/        # build-android-apk.sh
docs/android.md # Android toolchain/build/test guide
```

## Task System
Tasks live in `specs/tasks/`. Each task file defines:
- Goal, dependencies, spec references
- Files to create/modify
- Implementation steps
- Acceptance criteria

### Working on a Task
- Read the task file fully
- Load referenced spec sections
- Implement following code style
- Check code format `make format-check` & fix Code Formatting (`make format`) 
- Code Review & Fixes
- Verify Acceptance Criteria (`make test`)
- Update Acceptance Criteria
- Mark status as `done` in the task file
- Update the Notes

### Task Status Values
- `pending` — not started
- `in_progress` — actively working
- `done` — completed and verified

## Specs
- `specs/game/` — Tech-agnostic game logic (10 specs)
- `specs/raylib-cpp/` — C++ implementation specs (6 specs)
- `specs/tasks/` — Implementation task breakdown (40 tasks)

## Testing
- Add unit tests in `src/logic/test_*.cpp` for pure, deterministic logic when it makes sense
- Keep tests close to the task that owns the behavior
- Tests compile WITHOUT raylib (pure logic only)
- Use doctest framework
- Deterministic seeding: `std::mt19937 rng(42)`
- Use `CHECK(...)` not `REQUIRE(...)`
- SFX synthesis tests live in `src/logic/test_sfx_synth.cpp` (T046: the eight
  synthesized effects' durations/peak ceilings/RMS targets/determinism are
  gated there, not by the asset freeze; see `docs/audio.md`)

## Key Conventions
- All structs use composition (has-a), not inheritance
- Virtual dispatch only on Screen hierarchy (4 classes)
- ResourceManager owns all loaded resources (const ref access)
- GameState passed by mutable reference
- Logic layer has zero raylib includes
- Render layer has zero game logic
- Always use named constants instead of hardcoded string literals or magic values.
  The codebase provides compile-time constants in headers like `core/slugs.h`
  (`Cards::*`, `Heroes::*`). Hardcoded strings are discouraged — they cause
  silent bugs when identifiers change and are not caught by the compiler.
