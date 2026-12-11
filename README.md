# Forward Game Jam Version — Raylib Recreation For Study

A roguelike card-dungeon crawler.

## Overview

"Forward" (Game Jam version) is a roguelike card-dungeon crawler. The player drops a hero card into an abyss and navigates through rows of face-down cards, flipping them to reveal monsters, shields, healing, gold, or special items. The goal is to survive and reach the bottom.

This project recreates the original game jam version using Raylib & C++.

## Quick Start

```bash
make run        # CMake build (via compatibility Makefile) + run
make test       # unit tests (178 cases / 11,234 assertions)
```

Requires CMake 3.25+ and Ninja. Dependencies (raylib 6.0, nlohmann/json
3.11.3, doctest 2.4.8) are pinned by verified SHA256 in `CMakeLists.txt` and
fetched automatically — no `vendor/` tree needed.

### Android

```bash
./scripts/build-android-apk.sh            # arm64-v8a debug-signed APK
./scripts/build-android-apk.sh armeabi-v7a
```

See `docs/android.md` for the pinned SDK/NDK/JDK toolchain and testing.

## Project Structure

```
cardgame-raylib/
├── specs/              # Game and implementation specs
├── assets/             # Game assets (images, fonts, data; audio is synthesized)
├── src/                # C++ source code
├── android/            # AndroidManifest.xml, NativeLoader.java, res/
├── scripts/            # build-android-apk.sh
├── docs/android.md     # Android build/test guide
├── CMakeLists.txt      # desktop + Android build (pinned FetchContent)
└── Makefile            # compatibility wrapper over CMake
```

## Specs

See `specs/README.md` for the spec-driven development workflow.

- **Game logic**: `specs/game/` — tech-agnostic game mechanics
- **Raylib/C++ implementation**: `specs/raylib-cpp/` — Raylib/C++ specific architecture and systems

## Assets

Shipped file assets live in `assets/` (images are gitignored/absent on a
true clean checkout; see `NOTICE`). Sound effects are **not** files:
all eight are synthesized in-process at load time by
`src/logic/sfx_synth.cpp` (zero shipped audio bytes; see
`docs/audio.md`). See `NOTICE` for provenance/licensing caveats before
any redistribution.

```
$ tree assets

assets
├── data
│   ├── biomes.json
│   ├── cards.json
│   ├── heroes.json
│   ├── items.json
│   └── levels.json
├── fonts
│   ├── Alegreya-Bold.ttf
│   ├── Alegreya-Regular.ttf
│   └── OFL-Alegreya.txt
└── img
    ├── biome-frame.png
    ├── bubble.png
    ├── card-back.png
    ├── card-bg-deco-no-value-dark.png
    ├── card-bg-deco-no-value.png
    ├── card-bg-deco.png
    ├── card-frame-brown.png
    ├── card-frame-gray.png
    ├── card-frame-orange.png
    ├── card-frame-purple.png
    ├── card-frame-red.png
    ├── card-frame-yellow.png
    ├── cards.png
    ├── chest-frame.png
    ├── click.png
    ├── hero-frame.png
    ├── hit.png
    ├── icons.png
    ├── light-frame.png
    ├── pointer.png
    ├── shards.png
    └── shield-stat.png

3 directories, 29 files

```

## Dependencies

Pinned via CMake FetchContent with verified `URL_HASH` values (raylib 6.0,
nlohmann/json 3.11.3, doctest 2.4.8 for tests). No vendored libraries.

## Target Platforms

| Platform | Build | Status |
|----------|-------|--------|
| Linux Desktop | `make run` | Primary |
| Web (WASM) | ` ` | Legacy only (not part of the CMake build) |
| Android (arm64-v8a, armeabi-v7a) | `./scripts/build-android-apk.sh <ABI>` | Debug-signed APK (T036) |

## Credits

- Original game: https://twotinydice.itch.io/forward ( https://html-classic.itch.zone/html/1314748/index.html )
- Recreation For Study purposes only
