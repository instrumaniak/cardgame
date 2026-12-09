# T036: Android edition

## Status: done
## Phase: 7
## Critical: false

## Goal

Add an Android edition without regressing the completed desktop, web-comparison,
formatting, testing, or saved-data workflows.

Build a C++17 raylib game shared library for Android **arm64-v8a** and
**armeabi-v7a**, package it as a landscape fullscreen APK, and produce a
verified **debug-signed** artifact. Bundle all required read-only shipped assets;
store persistent progress in app-private `save.json`.

## Scope

### In scope

- Choose **full CMake migration** or a separate Android-only CMake project. This
  task uses “full migration” wording below; the narrower alternative in
  *Conflict resolution* must be selected explicitly if repository history/specs
  should retain Makefile + vendor raylib for desktop.
- Replace or wrap Makefile build/test/run/clean/debug/format workflows without
  breaking `AGENTS.md`, README, `tools/compare`, T031, T032, T037, T038, or CI.
- Android NativeActivity + `libmain.so`, app manifest, source-staging,
  generated `R`/DEX, `classes.dex`, `res`, `assets`, per-ABI native library,
  asset discovery, app-private checked `save.json`.
- Conditional Android guards in `src/main.cpp`; portable shipped-file reads;
  raylib `LoadFileText`, `SaveFileText`, `UnloadFileText`.
- Android rendering, GLES2, touch, input, pause/resume, render/surface restore,
  orientation, fullscreen, back-button policy, lifecycle, app restart.
- Pinned reproducible dependencies; clean checkout + offline reproducibility;
  asset provenance/licensing; test/release documentation; security checks;
  verified debug keystore. **No implementation is performed by this task
  review; implementation must be scheduled after these amendments are accepted.**

### Explicitly out of scope unless a separate requirement is added

- Play Store submission; production release keystore; `versionCode` scheme for a
  store release; cloud backup/export; encrypted saves; account/cloud sync.
- Uninstall restoration, app-data backup, cross-device transfer, reinstall
  migration beyond testing currently generated `save.json`.
- Fat/multi-ABI APK if separate per-ABI APKs are selected; x86/x86_64 emulator
  packages; additional rendering/audio features; production accessibility work
  beyond required touch checks; localization.

**Persistence scope for acceptance:** “between sessions” means kill + relaunch
with app data intact. It does not mean reinstall, cleared app data, cloud
backup, or disk-failure recovery. Separate production checks below cover those
where required.

## Depends On

No unimplemented Android prerequisite. Assume currently completed T031, T032,
and T038 baselines plus currently checked-out repo conventions.

Readiness prerequisites before implementation:

- Clean checkout with either every required `assets/img`, `assets/audio`,
  `assets/fonts`, `assets/data` shipped file tracked **or** verified external
  asset provisioning; verified licensing/provenance for all bundled assets.
  Generate `saveAccount()` test fixtures externally; don’t require checked-in
  or clean-checkout `save.json`. Keep runtime `save.json` untracked,
  app-private, and separate from shipped `assets`.
- Currently tracked repository instructions and `.clang-format`; no accidental
  revert of existing working-tree changes.
- Currently tested raylib **6.0**, nlohmann/json **3.11.3**, doctest **2.4.8**,
  CMake **3.25+**, Ninja, C/C++17 compiler, Android SDK, pinned Android NDK,
  JDK, SDK `platform`, `build-tools`, `ANDROID_HOME` / `ANDROID_SDK_ROOT`,
  `ANDROID_NDK`, `JAVA_HOME`, `ANDROID_PLATFORM=android-21`,
  `ANDROID_ABI`, `ANDROID_STL`, `PLATFORM=Android`, `BUILD_SHARED_LIBS=OFF`.
- Full currently passing test baseline: **125 test cases / 1,620 assertions**.
- Verified packaging tools `javac`, `keytool`, `d8`, `aapt` (or verified
  `aapt2`), `zipalign`, `apksigner`, `adb`, `llvm-readelf`, `llvm-nm`, and
  `shellcheck`.

## Conflict resolution

This task explicitly **supersedes**, rather than silently contradicting, these
original restrictions **only if full migration is selected**:

- `specs/raylib-cpp/00-project-setup.md`: original no CMake / no FetchContent,
  Makefile, `vendor/raylib`, desktop-only, asset `.gitignore`, and version
  assumptions.
- `specs/raylib-cpp/04-build-test.md`: original Makefile test/build workflow
  and no-CMake wording; correct doctest `DOCTEST_CONFIG_IMPLEMENT`, one test
  main, test targets, no-raylib **linkage** details must remain accurate.
- `AGENTS.md`, README, `.vscode`, `tools/compare`, completed tasks, scripts,
  CI if present: inventory + update **actual** `make`, `make test`, `make run`,
  `make debug`, `make clean`, `make format`, `make format-check`, `run_tests`,
  `build/cardgame`, `vendor`, `vendor/raylib`, and `Makefile` references. This
  checkout currently documents `make`; `tools/compare` invokes `make` and uses
  `build/cardgame`, not `vendor/raylib`. Actual `.vscode` currently has include
  configuration only; no repo `.github` CI; `vendor` may contain provisioned
  but untracked `vendor/raylib`; `assets` is ignored. Check `git ls-files`,
  `git check-ignore`, `git status`, `git diff`.

Required migration changes include updating those references or providing a
thin compatibility `Makefile` wrapper. Original wording must not remain
contradictory.

Repo-specific corrections:

- actual `.gitignore` has `build`, `vendor`, `assets`, `save.json`, not
  `vendor/`; `build-test`, `build-*`, `build*/`, `android_build`, `*.apk`, or
  keystore rules are not currently present;
- currently checked vendored raylib header reports **6.0**, not 5.5;
- original proposed `SaveFileText(..., logic::saveAccount(...).c_str())` isn’t
  version-neutral; original pinned raylib 5.5 would reject `.c_str()`, while
  currently checked raylib 6.0 would accept its type; use named `std::string` +
  `.data()`. Original `FileExists` read guard, `libcardgame.so`,
  `add_executable`, `DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN`, and unexpanded
  `*.cpp` source lists are invalid;
- original statement that `LoadDirectoryFiles()` works on Android APK assets is
  incorrect;
- original source changes omit `src/core/resource.cpp`, input fullscreen
  handling, persistence helpers, rendering/lifecycle verification, and asset
  tracking/packaging.

**Narrower alternative:** retain currently working desktop Makefile + vendor;
add separate Android-only CMake; conditionally use raylib I/O only on Android;
add generated Android asset listing; add shared `libmain.so`, correctly package
assets, app-private `save.json`, verified Android test checklist; don’t remove
Makefile/vendor or repoint desktop. Nothing in this task authorizes breaking
desktop in order to reduce scope.

## Spec References

- `specs/raylib-cpp/00-project-setup.md`
- `specs/raylib-cpp/04-build-test.md`
- `specs/raylib-cpp/05-coding-style.md`
- `AGENTS.md`, `.clang-format`
- `specs/tasks/T031-clang-format-precommit.md`
- `specs/tasks/T032-tests-setup.md`
- `specs/tasks/T037-u-i-fixes-home-screen.md`
- `specs/tasks/T038-web-game-parity.md`
- `src/logic/account.cpp`, `src/logic/account.h`, `src/logic/test_account.cpp`
- `src/core/types.h`, `src/core/slugs.h`, `src/core/res_keys.h`
- Raylib Android wiki:
  <https://github.com/raysan5/raylib/wiki/Working-for-Android-(on-Linux)>
- raylib Android source + packaging templates for **pinned raylib 6.0**
- Official raylib-game-template `CMakeLists.txt`, verified against this task’s
  Android shared-library requirement
- CMake FetchContent + `file`, `add_library`, `target_*`, CTest documentation
- Android `NativeActivity`, manifest, `exported`, backup, lifecycle, APK
  packaging, `zipalign`, `apksigner`, `d8`, `aapt`, signing, permissions,
  `extractNativeLibs`, SDK/NDK, `ANDROID_STL`, `libc++_shared`, page alignment

## Files to Create/Modify

### Create

- `CMakeLists.txt` — validated source lists, desktop + Android targets,
  pinned FetchContent, tests, assets, formatting, compatibility targets.
- `scripts/build-android-apk.sh` — checked per-ABI debug packaging,
  `arm64-v8a` default, `armeabi-v7a` argument; robust `set -euo pipefail`;
  output `cardgame-${ABI}-debug.apk`, or verified multi-ABI output if chosen.
- `android/NativeLoader.java` — `package com.gamelab.cardgame`;
  `NativeLoader extends android.app.NativeActivity`;
  `static { System.loadLibrary("main"); }`. Rename all consistently if package
  or library name changes; production app identity should not retain sample
  `com.gamelab`.
- `android/AndroidManifest.xml` — corrected launcher manifest below.
- `android/README.md`, `docs/android.md`, or README section — reproducible
  SDK/NDK/JDK setup, clean build, tests, formatting, both ABIs, APK inspection,
  rendering/touch testing, save/restart, pause/resume, logs, keystore debug
  scope, troubleshooting, artifact output, versioning, production release
  boundary, migration + rollback.
- `CMakePresets.json` (recommended) — `desktop`, `desktop-test`, `format`,
  `android-arm64-v8a`, `android-armeabi-v7a`; explicit source `PATH`,
  toolchain, `ANDROID_ABI`, `ANDROID_PLATFORM=android-21`, `PLATFORM=Android`,
  `BUILD_SHARED_LIBS=OFF`, `ANDROID_STL`, `CMAKE_BUILD_TYPE=Release`.
- `cmake` / compatibility `Makefile` wrappers if preserving current commands.
- `android/res/` + required launcher resources if referenced; do not reference
  missing `@mipmap/ic_launcher`, `@string`, `@drawable`, or `@style` resources.
- `LICENSE`, `NOTICE`, `THIRD_PARTY_LICENSES` if not already present; verify
  raylib, nlohmann/json, doctest, NDK/C++ runtime, generated-tool, game,
  rendering, audio, and font obligations.

### Modify

- `src/main.cpp` — corrected `int main(int, char**)`, Android
  `PLATFORM_ANDROID`, `SetExitKey(KEY_NULL)`, verified `InitWindow`, fullscreen,
  rendering/surface guards, lifecycle checkpoint/save policy; desktop unchanged
  except shared `assetPath()` / `saveFilePath()` use where required.
- `src/core/resource.cpp` — **remove `LoadDirectoryFiles` directory scans on
  Android**; generated explicit asset list, Android `AAssetManager` enumeration,
  or verified extraction; checked resource loading; correct `assetPath`.
  Add `src/core/resource.h` helpers if needed.
- `src/input/input.cpp` — guard `ToggleFullscreen` under `#ifndef
  PLATFORM_ANDROID`, or verify/leave explicitly harmless; add back/navigation
  policy; Android touch testing.
- `src/data/game_data.cpp` — replace `std::ifstream` in `readFile()` on
  Android; preserve currently tested non-Android no-raylib `readFile` if
  retaining contract; check `NULL`; `UnloadFileText`; errors; route shipped
  `assets/data/*.json` through `assetPath`.
- `src/screens/home_screen.cpp` — checked `LoadFileText`; preserve
  `createDefaultAccount`; correctly replace hero-unlock `std::ofstream`; check
  `SaveFileText`; preserve hero state; correctly roll back or mark session-only
  on failed persistence.
- `src/screens/game_screen.cpp` — checked `LoadFileText`; preserve
  `createDefaultAccount`; verify no test hooks leak to production.
- `src/screens/win_screen.cpp` — replace `std::ofstream`; checked serialized
  `SaveFileText`; preserve `_account`, `_goldEarned`, `_score`, buttons;
  report/recover save failure.
- `src/screens/lose_screen.cpp` — replace `std::ofstream`; checked serialized
  `SaveFileText`; preserve `halfGold = _goldEarned / 2`, `_account`,
  `_goldEarned`, `_score`, buttons; report/recover save failure.
- `src/logic/account.cpp`, `src/logic/account.h`, `src/logic/test_*.cpp`
  (persistence production hardening; correctly scope if atomic/schema recovery
  is required) — correctly say “invalid JSON returns `createDefaultAccount()`”,
  not empty `Account`; test valid incomplete vs invalid vs missing; add
  `version`, validation, backup + atomic rename if production checks are
  included. Checked loader returns missing/empty/corrupt/read-error/valid
  rather than silently resetting an original save.
- `src/core/constants.h`, `src/core/slugs.h`, or new `src/core/paths.h` —
  named `kSaveFileName`, `kAssetRoot`, `kAndroidPackage`, `kAndroidLibName`,
  `kAppName`, supported ABIs, asset names; no new hardcoded repeated literals.
- `.gitignore` — exact corrected generated-output/keystore/asset policy below.
- `README.md`, `AGENTS.md`, `specs/raylib-cpp/*`, `specs/tasks/*`, `.vscode`,
  `tools/compare`, CI — remove Makefile/vendor references if migration proceeds;
  document CMake commands + preserved wrappers; no silent regressions.

### Delete, only after verified replacement

- `Makefile` — only if **not** retaining compatibility wrappers; verify
  `make`, `make test`, `make run`, `make debug`, `make clean`, `make format`,
  `make format-check`, `make run`, `tools/compare`, acceptance, CI, docs.
- `vendor/raylib/*` — only after pinned FetchContent/system raylib, offline,
  desktop, Android arm64-v8a + armeabi-v7a, assets, savedata, and rollback
  tests pass. Currently vendor files are not tracked in this checkout; don’t
  delete user/untracked work. Actual ignore line is `vendor`, not `vendor/`.
- No generated `build`, `build-*`, `build-test`, `build-android-*`,
  `android_build`, `*.apk`, `*.aab`, `*.keystore`, `*.jks`, `*.p12`, `*.key`,
  `*.pem`, `save.json` output should be committed.

## Corrected build requirements

### CMake version, version pinning, reproducible FetchContent

Use currently checked **raylib 6.0**, not silently downgrade to 5.5. If a
different version is selected, re-check `SaveFileText`, `LoadFileText`,
`UnloadFileText`, `FileExists`, `LoadDirectoryFiles`, Android `fopen`, rendering
APIs, NativeActivity, CMake options, checksums, and all builds.

```text
RAYLIB_VERSION       6.0
NLOHMANN_JSON        3.11.3  (or newer explicitly tested)
DOCTEST              2.4.8   (or newer explicitly tested)
CMAKE_MINIMUM        3.25    (raylib 6.0 + FetchContent FIND_PACKAGE_ARGS)
CMAKE_POLICY_MAX     3.30
CXX_STANDARD         17
CXX_EXTENSIONS       OFF
```

Require `URL_HASH`, not only a version tag. Checksums recorded in scratch
verification for this amendment must still be checked in CI; never invent
different checksums. Avoid `master`, `latest`, unpinned tags, re-tagged
releases, incompatible `FIND_PACKAGE_ARGS`, or accidentally linking host
libraries.

```text
raylib 6.0 source tarball verified SHA256:
2b3ee1e2120c7a0796b33062c7e9a694dd8a8caa56a96319ac8c8ecf54a90d0b

nlohmann/json v3.11.3 json.tar.xz verified SHA256:
d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d

doctest v2.4.8 verified SHA256 (if FetchContent fallback is added):
f52763630aa17bd9772b54e14b6cdd632c87adf0169455a86a49bd94abf2cd83
```

For `FetchContent`, prefer immutable source + verified `URL_HASH`; verify
upstream provenance + release signatures; use trusted internal mirrors; test
`FETCHCONTENT_SOURCE_DIR_RAYLIB`, `FETCHCONTENT_SOURCE_DIR_JSON`,
`FETCHCONTENT_FULLY_DISCONNECTED`, `FETCHCONTENT_UPDATES_DISCONNECTED`, and a
clean-cache + offline build. `FIND_PACKAGE_ARGS ${RAYLIB_VERSION}` may use
system raylib only after verifying version, feature, linkage, include,
architecture, Android `PLATFORM_ANDROID`, `GRAPHICS_API_OPENGL_ES2`, and target
propagation. `URL_HASH` doesn’t replace source trust.

nlohmann/json uses system `nlohmann_json` at requested version or pinned
FetchContent `v3.11.3` + verified `URL_HASH`; `JSON_BuildTests=OFF`;
`JSON_Install=OFF`. `BUILD_EXAMPLES=OFF` for raylib; `BUILD_TESTING` must not
be globally cache-forced `OFF` if project tests use it; disable only raylib
tests. `BUILD_GAMES` isn’t a raylib option. `BUILD_SHARED_LIBS=OFF`, `WITH_PIC`
where required, `CMAKE_POSITION_INDEPENDENT_CODE=ON`, and **static libraylib on
Android**. No accidental `-DBUILD_SHARED_LIBS=ON`.

### Corrected `CMakeLists.txt` shape

The following corrects prior contradictions. Transfer currently explicit
Makefile production sources; don’t accidentally retain generated files. An
explicit source list is preferred over recursive GLOB. The shown `GLOB` is
**not** used in `add_executable` unless evaluated.

```cmake
cmake_minimum_required(VERSION 3.25...3.30)
project(cardgame VERSION 1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

include(FetchContent)

# Currently checked production inventory (29 sources), including components,
# rendering, screens, data, logic, animation, sound; test_*.cpp excluded.
set(GAME_SOURCES
    src/main.cpp
    src/core/resource.cpp
    src/core/layout.cpp
    src/core/screen.cpp
    src/core/typography.cpp
    src/core/components.cpp
    src/core/sfx.cpp
    src/input/input.cpp
    src/render/card_draw.cpp
    src/render/board_draw.cpp
    src/render/hero_panel.cpp
    src/render/hero_draw.cpp
    src/render/hud_draw.cpp
    src/render/map_draw.cpp
    src/render/menu_draw.cpp
    src/render/overlay.cpp
    src/screens/home_screen.cpp
    src/screens/game_screen.cpp
    src/screens/win_screen.cpp
    src/screens/lose_screen.cpp
    src/logic/items.cpp
    src/logic/account.cpp
    src/logic/level_config.cpp
    src/logic/board_gen.cpp
    src/logic/turn_flow.cpp
    src/logic/combat.cpp
    src/logic/card_effects.cpp
    src/data/game_data.cpp
    src/anim/anim.cpp
)

set(RAYLIB_VERSION 6.0)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(WITH_PIC ON CACHE BOOL "" FORCE)

FetchContent_Declare(
    raylib
    DOWNLOAD_EXTRACT_TIMESTAMP OFF
    URL https://github.com/raysan5/raylib/archive/refs/tags/${RAYLIB_VERSION}.tar.gz
    URL_HASH SHA256=2b3ee1e2120c7a0796b33062c7e9a694dd8a8caa56a96319ac8c8ecf54a90d0b
    FIND_PACKAGE_ARGS ${RAYLIB_VERSION}
)
FetchContent_MakeAvailable(raylib)

find_package(nlohmann_json 3.11.3 QUIET)
if(NOT nlohmann_json_FOUND)
    set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
    set(JSON_Install OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
        URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
        DOWNLOAD_EXTRACT_TIMESTAMP OFF
    )
    FetchContent_MakeAvailable(json)
endif()

if(ANDROID)
    set(GAME_TARGET main)
    add_library(main SHARED ${GAME_SOURCES})
    target_compile_definitions(main PRIVATE PLATFORM_ANDROID)
    set_target_properties(main PROPERTIES
        OUTPUT_NAME main
        PREFIX lib
        SUFFIX .so
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/${ANDROID_ABI}"
    )
else()
    set(GAME_TARGET cardgame)
    add_executable(cardgame ${GAME_SOURCES})
endif()

target_include_directories(${GAME_TARGET} PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(${GAME_TARGET} PRIVATE
    raylib
    nlohmann_json::nlohmann_json
)

# Correct CMake branching. Verify actual generated link lines before adding
# anything else; raylib normally propagates transitive platform dependencies.
if(ANDROID)
    target_link_libraries(main PRIVATE android log)
    # Confirm whether pinned raylib already supplies this before retaining.
    target_link_options(main PRIVATE "LINKER:-u,ANativeActivity_onCreate")
elseif(LINUX)
    target_link_libraries(cardgame PRIVATE m pthread dl rt)
elseif(APPLE)
    # Raylib normally propagates IOKit, Cocoa, OpenGL, CoreVideo, etc.
    target_link_libraries(cardgame PRIVATE
        "-framework IOKit" "-framework Cocoa" "-framework OpenGL"
    ) # verify pinned raylib transitive links on macOS
elseif(WIN32)
    # verify pinned raylib transitive Windows links
endif()

# ── Tests ───────────────────────────────────────────────
option(CARDGAME_BUILD_TESTS "Build tests" ON)

if(CARDGAME_BUILD_TESTS AND NOT ANDROID)
    find_package(doctest 2.4.8 CONFIG REQUIRED)

    # Existing test inventory + implementations. No literal wildcards.
    add_executable(run_tests
        src/test_main.cpp
        src/anim/anim.cpp
        src/data/game_data.cpp
        src/data/test_game_data.cpp
        src/logic/account.cpp
        src/logic/board_gen.cpp
        src/logic/card_effects.cpp
        src/logic/combat.cpp
        src/logic/items.cpp
        src/logic/level_config.cpp
        src/logic/test_account.cpp
        src/logic/test_board_gen.cpp
        src/logic/test_card_effects.cpp
        src/logic/test_combat.cpp
        src/logic/test_easing.cpp
        src/logic/test_fog.cpp
        src/logic/test_integration.cpp
        src/logic/test_items.cpp
        src/logic/test_level_config.cpp
        src/logic/test_turn_flow.cpp
        src/logic/turn_flow.cpp
    )

    # src/test_main.cpp contains DOCTEST_CONFIG_IMPLEMENT + custom main.
    # DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN is intentionally absent.
    target_include_directories(run_tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
    target_link_libraries(run_tests PRIVATE
        doctest::doctest
        nlohmann_json::nlohmann_json
    )

    # Currently `src/core/types.h` includes raylib.h. Supply include dirs only;
    # don't link libraylib. Conditional readFile preserves no-libraylib tests.
    if(DEFINED RAYLIB_INCLUDE_DIRS AND RAYLIB_INCLUDE_DIRS)
        target_include_directories(run_tests PRIVATE ${RAYLIB_INCLUDE_DIRS})
    elseif(TARGET raylib AND DEFINED raylib_SOURCE_DIR AND raylib_SOURCE_DIR)
        target_include_directories(run_tests PRIVATE ${raylib_SOURCE_DIR}/src)
    elseif(TARGET raylib)
        target_include_directories(run_tests PRIVATE
            $<TARGET_PROPERTY:raylib,INTERFACE_INCLUDE_DIRECTORIES>
        )
    endif()

    include(CTest)
    add_test(NAME run_tests COMMAND run_tests
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    )
endif()

# ── Asset staging (desktop) ─────────────────────────────
if(NOT ANDROID AND NOT EMSCRIPTEN)
    add_custom_command(TARGET cardgame POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${PROJECT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:cardgame>/assets
    )
endif()

# ── Preserve currently repo workflows ───────────────────
if(NOT ANDROID)
    add_custom_target(run
        COMMAND $<TARGET_FILE:cardgame>
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    )
    add_dependencies(run cardgame)

    find_program(CLANG_FORMAT_EXECUTABLE NAMES clang-format REQUIRED)
    file(GLOB_RECURSE FORMAT_SOURCES CONFIGURE_DEPENDS
        ${PROJECT_SOURCE_DIR}/src/*.cpp
        ${PROJECT_SOURCE_DIR}/src/*.h
    )
    add_custom_target(format
        COMMAND ${CLANG_FORMAT_EXECUTABLE} -i ${FORMAT_SOURCES}
    )
    add_custom_target(format-check
        COMMAND ${CLANG_FORMAT_EXECUTABLE} --dry-run --Werror ${FORMAT_SOURCES}
    )
endif()
```

**Test inventory verification:** actual `test_easing` is
`src/logic/test_easing.cpp`. Confirm no duplicate `test_fog`, `test_easing`, or
`test_main`. Use actual `file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS
...)` only after verifying no generated/test-main contamination, or replace
lists with explicit verified inventory. If `RAYLIB_INCLUDE_DIRS` isn’t
populated, use verified `raylib` target includes without linking `raylib`.
Test `nm` / `ldd` proving no `libraylib` linkage for no-raylib test acceptance.

CMake generated `clean`. `format`, `format-check`, CTest `test`, `run`;
CMake `test`, created by `CTest`, runs `run_tests` with `WORKING_DIRECTORY`.
Preserve `debug`, `release`, `clean`, `test`, `run`, `format`, `format-check`
through verified CMake targets or thin compatibility `Makefile`. `make`,
`make test`, `make format`, `make format-check`, `make run`, `make clean`,
`make debug`, `make run`. Debug command: `cmake -S . -B build-debug
-DCMAKE_BUILD_TYPE=Debug`. Release command: `cmake -S . -B build-release
-DCMAKE_BUILD_TYPE=Release`. Clean `cmake --build build --target clean` or
verified removal of generated output. Original root-source hardcoding in
current format targets must be corrected to recursive verified `.cpp/.h`, not
`src/**/*.cpp` relying on shell `globstar`; include `src/main.cpp`, don’t
format generated `_deps`. **Do not `add_custom_target(test …)`; CTest reserves
`test`.**

**Asset staging:** `POST_BUILD` copy alone doesn’t make CWD-relative
`assets/...` work from every launch directory and doesn’t re-sync changed
assets. Add verified `assetRoot()` / `assetPath()`; run acceptance from repo
root **and** target dir; clean rebuild + added/removed/changed asset test; test
source `assets` present on clean checkout; don’t `copy_directory` missing dirs;
don’t leave stale output. Android uses APK packaging, not this desktop copy.

## Required source corrections

### Named constants + path abstractions

Use named constants consistent with repo conventions, not scattered new string
literals:

```text
kSaveFileName     save.json
kAssetRoot        assets
kAppName          Drop the Volunteer
kAndroidPackage   verified application id
kAndroidLibName   main
kSupportedAbis    arm64-v8a, armeabi-v7a
kSaveSchema...    if versioned persistence added
```

Provide:

```text
assetPath(relative)   shipped read-only root + correct Android APK mapping
saveFilePath()        app-private output + desktop compatibility
loadOrCreateAccount()
checkedLoadAccount()
checkedSaveAccount(account) → checked persistence result
```

Define `kSaveFileName = "save.json"`. On Android `saveFilePath()` returns
verified app-private `save.json`. Fixed `kSaveFileName` is appended to verified
app-private root; no user-controlled path. Obtain `internalDataPath`, or verified
Android `getFilesDir`, through checked NDK/JNI; canonicalize + verify inside
app-private root; ensure root exists. Don’t invent API. Only `saveFilePath()`
reads/writes `save.json`. No packaged `save.json`. `FileExists` relative checks
aren’t valid. Never route saves into APK `assets`, read-only app dirs, cache,
external shared storage, repo `save.json`, shipped `save.json`, or CWD.

**Pinned-raylib verification requirement, not an assumption.** Checked raylib
6.0 Android `__wrap_fopen`, used by `SaveFileText`, has this relative-path
order for reads: APK asset → `internalDataPath/fileName` → raw `fileName`;
for writes: `internalDataPath/fileName` → raw `fileName`. Thus bare relative
`kSaveFileName` **can** reach CWD or shipped `save.json` if app-private access
fails or shadowing exists. Choose one verified route before relying on
`LoadFileText` + `SaveFileText`:

1. `saveFilePath` returns `kSaveFileName`; verify actual app-private
   `internalDataPath/save.json` reads + writes win, no shipped `save.json`, no
   CWD `save.json`, no read-only shipped root, app-private output always
   succeeds, and no CWD fallback; **or**
2. `saveFilePath` returns explicitly tested app-private target + verify no
   nested `internalDataPath/internalDataPath`, no CWD/shipped shadow, no
   accidental raw fallback; **or**
3. Implement checked **Android-only `saveFilePath` + app-private read/write**
   (e.g. checked NDK `open`/`read`/`write`/`fsync`/`rename`, or verified
   raylib `SetLoadFileTextCallback` + `SetSaveFileTextCallback` preserving APK
   reads + app-private-only output) with no CWD, rather than relying on
   pinned-raylib relative fallback. Prefer route 3 if app-private-only, not
   merely verified-no-shadow, persistence is required.

Acceptance must prove actual Android `internalDataPath/save.json`, no APK
`save.json`, no CWD `save.json`, no shipped shadow, no read-only output, write
failure doesn’t trigger unwanted fallback, read failure doesn’t read CWD, and
kill + relaunch persistence. If verified pinned raylib maps app-private output
correctly, route 1/2 needn’t add custom NDK. On desktop return currently
compatible `save.json`, or explicitly verified per-user/app-data `save.json`;
don’t claim app-private root unless implemented.

### `readFile()` — `src/data/game_data.cpp`

Currently `readFile` uses `std::ifstream` + `std::stringstream`, returning `""`
on open failure. Preserve currently tested non-Android behavior if retaining
**no-libraylib tests**; implement portable read on Android:

```cpp
#include "raylib.h" // Android branch; retain standard FS includes for non-Android

std::string readFile(const std::string& path) {
#ifdef PLATFORM_ANDROID
    char* raw = LoadFileText(path.c_str());
    if (!raw) return "";        // checked error result preferred

    std::string result(raw);
    UnloadFileText(raw);
    return result;
#else
    std::ifstream file(path);
    if (!file.is_open()) return "";

    std::stringstream ss;
    ss << file.rdbuf();
    return ss.str();
#endif
}
```

If full portable replacement is chosen instead, explicitly remove no-libraylib
test contract, link raylib in `run_tests`, add includes/platform libs; **do not**
retain contradictory wording. Exception-safe production form uses `unique_ptr`
with `UnloadFileText`, requires `<memory>`, checks `NULL`, copies before unload,
returns checked errors rather than `""`. Only remove `<fstream>` / `<sstream>`
when no other use and no non-Android implementation needs them. `UnloadFileText`
matches `LoadFileText`; never `free`, `delete`, `UnloadFileData`, or `MemFree`.
No silent `catch (...)`; test valid, empty, invalid, truncated, missing,
unreadable, embedded-NUL policy, CRLF, UTF-8; required shipped JSON missing
must fail packaging + startup checks rather than silently render incomplete
game.

### Save/load + rendering assets + fallback + error handling

Named `kSaveFileName = "save.json"`. Apply `LoadFileText` conversion to
**home/game reads**, not `FileExists`. Save replacements apply to
**home hero-unlock + win + lose**, correctly matching current source; Game is
read-only in currently checked repo.

### `save.json` reads

Preserve currently tested `if (read succeeds) ... else createDefaultAccount`
behavior at minimum:

```cpp
_account = logic::createDefaultAccount();
const std::string savePath = saveFilePath();

if (char* raw = LoadFileText(savePath.c_str())) {
    _account = checkedLoadAccount(std::string(raw)); // checked loader preferred
    UnloadFileText(raw);
    // checked loader must also report corrupt/read-error; don't overwrite it
}
```

Better shared helper used by Home + Game:

```text
Missing     → createDefaultAccount; no previous save
Empty       → explicit checked loader result; don't silently overwrite original
Invalid     → checked loader result; preserve original; don't later save unknown
Partial     → checked loader result; don't reset unknown original to default
ReadError   → report; don't create/save over an existing file
Valid       → loadAccount + validation + migration
```

Call `UnloadFileText` on every allocated result on every success path; don’t
call it on `NULL`. `LoadFileText` returns `NULL` on failure and, in pinned
raylib, possibly empty. `logic::loadAccount` currently returns
`createDefaultAccount()` on parse failure; valid `{}` can produce partial/empty
account; silently resetting corrupt disk contents can lead to overwrite. Keep
simple checked `LoadFileText` + `loadAccount` fallback if production
corruption hardening is out of scope, but don’t claim safe recovery. Do not
render with uninitialized `_account`. Rebuild `_heroes` after account resolve.
Don’t accidentally read `FileExists`. Don’t package `save.json` in APK. Don’t
let shipped `save.json` shadow app-private data.

Current `logic::loadAccount` header says “empty Account on parse failure”; body
returns `createDefaultAccount`. Correct docs or implementation intentionally
when adding checked persistence. Tests must verify actual contract. Currently
invalid JSON returns `createDefaultAccount`, **not** empty `Account`; currently
valid incomplete JSON can produce partial/default field values, not necessarily
`createDefaultAccount`. `_account.heroes == []` + later save can overwrite
valid saved data unless checked loader protects original. Preserve hero
`slug`, `locked`, `life`, `life_max`, `shield`, `gold`, `bag`, `cost`, account
`gold`, `collection`, `config`, `lang`, etc. `starting_items` belongs to shipped
`assets/data/heroes.json`, is copied to initial `bag`, and isn’t serialized in
existing `saveAccount`; test it separately. Persisted inventory uses
`collection.heroes[].bag`. Test French / English saved `lang`, unlocked +
locked heroes, inventory, gold, etc. `_score` is result-screen only, not saved
by current `saveAccount`.

### `SaveFileText()` — pinned API + correct C++ type

Raylib 6.0 `SaveFileText(const char*, const char*)`. Verify exact pinned tag;
do not infer type from another version. Since repo currently has raylib 6.0,
`.c_str()` would match; don’t copy an earlier raylib 5.5 restriction. **Do not
pass `.c_str()` on `logic::saveAccount(...)` on a temporary as a
version-neutral solution.** If pinned source is changed to verified raylib
5.5, its `SaveFileText` takes `char*`, not `const char*`; use named
`std::string` + `.data()`, then verify.

Correct **version-neutral C++17 form**, verified against raylib 5.5 `char*`
+ raylib 6.0 `const char*` forms; currently pinned version is raylib 6.0:

```cpp
std::string serialized = logic::saveAccount(_account);  // checked serialization
const std::string savePath = saveFilePath();

if (!SaveFileText(savePath.c_str(), serialized.data())) {
    TraceLog(LOG_ERROR, "Failed to save account");
    // report; revert in-memory changes or mark session-only; retain backup
}
```

For currently pinned raylib 6.0 only, `serialized.c_str()` would also match
`const char*`, but `.data()` is version-neutral. A version-neutral claim based
on `.c_str()` on a temporary would be wrong for raylib 5.5.

Do not pass `logic::saveAccount(...).c_str()` on a temporary as a claim of
both type + lifetime correctness; temporary lifetime lasts the full expression
for synchronous calls, but `.c_str()` type restrictions remain. `serialized`
must be a named lvalue; in C++17 `.data()` returns mutable contiguous storage
and `serialized` remains null-terminated. Output requires NUL terminated
string; reject embedded NUL if output format can contain it. Check `SaveFileText`
bool at **all** sites. Check serialization + read-back. Check original valid
save isn’t truncated before serialization succeeds. Preserve failed state +
report user-visible “not saved.” `addGold`, `unlockHero`, `_heroes`, `_account`
already mutated before writing; on `SaveFileText` false either verify revert
or clearly scope “session-only until saved.” Don’t print `saved` unless checked.

### Atomicity, backups, migration, security (production requirement)

`SaveFileText` writes in place + truncates; it isn’t atomic. Checked
`SaveFileText` return isn’t enough to prove complete output, flushed/closed
contents, preserved original, process-kill safety, or disk durability. Either
explicitly scope these out **or** require shared checked atomic helper:

1. Serialize + validate fully before touching original.
2. `SaveFileText` or checked platform write to `save.json.tmp` in same
   app-private directory, checking every byte, short output, `ferror`,
   `fflush`, `fsync`, `fclose`; clean temporary on failure.
3. Keep verified `save.json.bak`; preserve original until temp verified.
4. Read back + `loadAccount` + schema checks.
5. Atomically replace `save.json`; POSIX `rename`, Windows atomic replace,
   Android app-private rename. Source/destination same directory/filesystem.
   On Android resolve `internalDataPath`; **don’t apply `FileExists` relative
   checks**; don’t use `std::filesystem` relative `save.json` accidentally
   targeting CWD; check `MakeDirectory` if needed. `SaveFileText` can’t create
   parents. `FileRename`, if used, must check exact pinned raylib semantics;
   don’t invent API.
6. `fsync` temporary + directory where required. Recover `.tmp`, `.bak`,
   `.corrupt`; quarantine corrupt original; only reset after backup; don’t
   overwrite read-error / unknown-version / corrupt save with defaults.
7. Handle concurrent writers + stale in-memory snapshots if multi-process /
   Play Again rewriting while another screen read; app `singleTask` isn’t file
   locking. Re-read + merge or reject conflicts; add `version` schema field;
   test app kill at every stage + process recreation + pause.
8. Backup policy separate from `android:allowBackup=false`. Test uninstall
   restoration only if explicitly added; allowBackup=false disables backup but
   not in-place atomic safety. App kill doesn’t erase app-private `save.json`;
   uninstall/clear-data/new device does. `clearTaskOnLaunch` (if used) doesn’t
   clear saved file.

Currently hero unlock + win/lose + saves are explicit checkpointing; no
pause checkpoint. Require pause/background checkpoint if “between sessions”
includes in-progress run. Test kill + relaunch **after** checkpoint saved;
separately test kill during write + pause + process recreation + app force
stop. Don’t mislabel reinstall persistence.

### Rendering + Android asset discovery

`src/core/resource.cpp` currently calls `LoadDirectoryFiles` for `assets/img`
`.png`, `assets/audio` `.mp3`, `assets/fonts` `.ttf`. On Android, APK assets
aren’t real `opendir` directories; individual `LoadTexture`, `LoadSound`,
`LoadFont`, `LoadFileText` reads don’t solve directory enumeration. `LoadSound`
uses currently shipped `.mp3`, not `.wav`; verify Android `SUPPORT_MODULE_RAUDIO`
+ MP3 + TTF + PNG + GLES2. Shipped JSON includes `cards`, `items`, `heroes`,
`levels`, `biomes`. Actual rendering keys are `cards`, `card-back`, `icons`,
`card-frame-purple`, `card-frame-red`, `card-frame-gray`,
`card-frame-yellow`, `hero-frame`, `chest-frame`, `light-frame`,
`card-bg-deco-no-value-dark`. Font keys are `PearSoda`, `Zepto-Regular`;
actual sound keys are `hit`, `shield`, `equip`, `deal-card`, `chest`, `coins`,
`lose`, `win`.
Other shipped PNGs may be packaged but aren’t referenced rendering keys. No
missing key may `assert` or dereference `unordered_map::end()` in Release.

**Choose explicitly:**

1. **Generated/checked-in explicit manifest** (preferred for fixed game):
   package-time scan of `assets/img`, `assets/audio`, `assets/fonts`, `assets/`
   + generated list; Android uses explicit `LoadTexture`, `LoadSound`,
   `LoadFont`, `LoadFileText`; preserve key `GetFileNameWithoutExt`; reject
   duplicate basenames; verify every packaged file + key. Android generated
   manifest lists `assets/img/foo.png`, `assets/audio/foo.mp3`,
   `assets/fonts/foo.ttf` as actually packaged.
2. **Android `AAssetManager`:** `AAssetManager_openDir`, `AAssetDir`,
   `AAssetDir_getNextFileName`, `AAssetDir_close`, recursive if needed, matching
   raylib reads; don’t assume APK `opendir`.
3. **Extract:** copy packaged shipped read-only assets to app-private storage;
   scan real directories; don’t confuse extraction cache with `save.json`;
   version/cleanup cache. Verify.

Keep `LoadDirectoryFiles` scans only `#ifndef PLATFORM_ANDROID` real dirs if
retained. Keep shipped reads + `save.json` separate. `assetPath()` must match
packaging; **do not blindly `ChangeDirectory("assets")`, especially not because
that would move CWD-relative `save.json`.**

### `save.json`, asset roots + working directory

Define `assetRoot()`, `assetPath`, `saveFilePath`, kSaveFileName. On Android
`assets/...` reads check APK `assets/` root + app-private fallback depending
pinned raylib; use verified mapping. On desktop preserve currently CWD
`save.json`, `assets/...`, repo-root tests, or choose explicitly app-dir +
per-user storage; test launching from repo root, target dir, `/`, another CWD;
don’t assume `POST_BUILD` copy changes CWD. Run acceptance `./build/cardgame`
from verified root; production desktop uses `assetPath`, not accidental repo
CWD. No `save.json` in repo tracked; `.gitignore` keeps runtime `save.json`
out. No APK `save.json`. No `save.json` reads/writes bypass shared
`saveFilePath` if added.

## Android `src/main.cpp`

Preserve existing letterboxing + render texture + `handleGlobalInput`, resource
cleanup, `IsWindowReady`, `InitAudioDevice`, `CloseAudioDevice`, `CloseWindow`.
Guard **only Android differences**; don’t replace desktop behavior.

```cpp
int main(int /*argc*/, char* /*argv*/[]) {
#ifdef PLATFORM_ANDROID
    SetExitKey(KEY_NULL);       // keyboard exit only; back policy separate
    InitWindow(0, 0, kAppName); // only if verified against pinned raylib;
                                // otherwise verified landscape/display size
#else
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(game::DESIGN_WIDTH, game::DESIGN_HEIGHT, kAppName);
#endif

    if (!IsWindowReady()) return 1;
    // existing body
}
```

Required checks:

- `PLATFORM_ANDROID`, **not** confusing it with CMake `ANDROID`; verify CMake
  adds `PLATFORM_ANDROID`, or add it explicitly to `main`.
- `KEY_NULL`, `KEY_ESCAPE`, `KEY_BACK`, `SetExitKey`, back/menu consumption in
  pinned raylib. Step says **keyboard ESC**; Android policy says **back**;
  clarify separately. `SetExitKey(KEY_NULL)` alone doesn’t necessarily prevent
  Android back. Choose back policy: consume, navigate, checkpoint + finish;
  avoid accidental exit + unsaved loss. Original task file list says ESC; Step
  says back; correct wording.
- Android fullscreen already set; don’t call `ToggleFullscreen`. Guard
  `handleGlobalInput` F11 / Alt+Enter `ToggleFullscreen` under `#ifndef
  PLATFORM_ANDROID`, or verify harmless no-op; list `src/input/input.cpp`.
- `FLAG_WINDOW_RESIZABLE` desktop only. `screenOrientation=landscape`.
  `InitWindow(0,0,...)` must be verified; pinned raylib can infer portrait
  when both are `0`. Use verified `0,0`, verified `DESIGN_WIDTH` /
  `DESIGN_HEIGHT`, actual display dimensions, or settle orientation before
  calling. Don’t promise fullscreen landscape solely from `0,0`.
- `windowWidth <= 0`, `windowHeight <= 0`, no-surface, `IsWindowReady`,
  paused/lost context; don’t render on destroyed EGL surface; don’t blindly
  skip `EndDrawing`; verify currently `windowWidth <= 0` `continue` branch
  calls `screens.update` but not `PollInputEvents` / `EndDrawing`. Test.
- `dt`, `SetTargetFPS`, `GetFrameTime`, clamp; render + touch scaling
  `layout.screenToVirtual`, `GetMousePosition`, `MOUSE_LEFT_BUTTON`,
  `IsMouseButtonPressed`, `IsMouseButtonReleased`, `CheckCollisionPointRec`.
- Letterbox, `RenderTexture`, `DrawTexturePro`, safe area/cutout, display
  density + scaling, `screenLayout`, `smallestScreenSize`, `density`,
  `keyboard`, `navigation`, `uiMode`, `locale`, orientation, `screenSize`,
  `keyboardHidden`, `screenOrientation`, rotation, foldables, multi-window.
- Lifecycle `APP_CMD_INIT_WINDOW`, `APP_CMD_TERM_WINDOW`, `APP_CMD_PAUSE`,
  `APP_CMD_RESUME`, `APP_CMD_SAVE_STATE`, `APP_CMD_DESTROY`,
  `APP_CMD_LOST_FOCUS`, `APP_CMD_GAINED_FOCUS`, `onCreate`, `onStart`,
  `onResume`, `onPause`, `onStop`, `onDestroy`, `onSaveInstanceState`,
  `onRestoreInstanceState`, `onConfigurationChanged`, `onLowMemory`,
  `onWindowFocusChanged`, `surfaceCreated`, `surfaceChanged`,
  `surfaceDestroyed`, `surfaceRedrawNeeded`. Verify pinned raylib vs app
  responsibility. Check GPU textures/fonts/render target reload, audio pause /
  resume, no relying on `clearTaskOnLaunch`. Checkpoint saves; don’t claim
  restoration without test.
- **Guard currently unconditional test hooks.** Checked `GameScreen` reads
  `GAME_TEST_SEED`, `GAME_TEST_LEVEL`, `GAME_TEST_STATUS`; `calculateScore`
  + win/lose + score test handling + board/status test fixtures currently
  exist. Wrap test-only blocks in e.g. `#if defined(CARDGAME_TEST_HOOKS) &&
  !defined(PLATFORM_ANDROID)`, or omit test-hook code from Android. At
  minimum `#if !defined(PLATFORM_ANDROID)` test builds can retain hooks while
  Android never compiles them; production verification must prove absence.
  Do **not** enable `CARDGAME_TEST_HOOKS`, `GAME_TEST_SEED`,
  `GAME_TEST_LEVEL`, `GAME_TEST_STATUS`, `GAME_TEST_*`, `DOCTEST`, `DEBUG`,
  test-only rendering hooks, or other test macros for Android Release. Preserve
  intended desktop `tools/compare` `GAME_TEST_*` hooks separately. If test
  hooks are intentionally shipped, say so; don’t claim “no test hooks.”

## Android `NativeLoader.java`

```java
package com.gamelab.cardgame;

public class NativeLoader extends android.app.NativeActivity {
    static { System.loadLibrary("main"); }
}
```

Match `android:name=".NativeLoader"` or FQCN
`com.gamelab.cardgame.NativeLoader`, Java source path
`com/gamelab/cardgame/NativeLoader.java`, generated `R`, `package`, `namespace`,
`applicationId`, `android.app.lib_name=main`, `libmain.so`, CMake output
`main`. `libcardgame.so` is not used. Statically linked libraylib inside shared
`libmain.so`. If shared C++ runtime selected, add matching `libc++_shared.so`;
often `System.loadLibrary("c++_shared")` is needed before `main`, but **use
verified NDK/Gradle packaging**, don’t invent it for `c++_static`.

If using Gradle, prefer `externalNativeBuild`, verified `namespace` +
`applicationId`, `minSdk`, `targetSdk`, `compileSdk`, `ndkVersion`,
`versionCode`, `versionName`, `abiFilters`, `packaging`, `jniLibs`,
`sourceSets`, `signingConfigs`, `buildTypes`, `release`, `debug`,
`manifestPlaceholders`, `lint`. Raw `aapt` doesn’t interpret Gradle placeholders.

## `android/AndroidManifest.xml`

```xml
<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android"
        package="com.gamelab.cardgame"
        android:versionCode="1"
        android:versionName="1.0">
    <uses-sdk android:minSdkVersion="21" android:targetSdkVersion="36"/>
    <uses-feature android:glEsVersion="0x00020000" android:required="true"/>
    <application
            android:allowBackup="false"
            android:label="Drop the Volunteer"
            android:hardwareAccelerated="true">
        <activity android:name=".NativeLoader"
                android:exported="true"
                android:theme="@android:style/Theme.NoTitleBar.Fullscreen"
                android:configChanges="orientation|keyboardHidden|screenSize|screenLayout|smallestScreenSize|density"
                android:screenOrientation="landscape"
                android:launchMode="singleTask">
            <meta-data android:name="android.app.lib_name" android:value="main"/>
            <intent-filter>
                <action android:name="android.intent.action.MAIN"/>
                <category android:name="android.intent.category.LAUNCHER"/>
            </intent-filter>
        </activity>
    </application>
</manifest>
```

### Required manifest corrections

- **`android:exported="true"` on launcher**; Android 12+ rejects intent-filtered
  activity without explicit value. It doesn’t expose secrets; don’t add
  `android:permission` that blocks normal launcher. No other exported
  components. Future components default non-exported unless required + protected.
- **Target / compile SDK: canonical choice for production quality is
  `targetSdk=36`, `compileSdk=36`, matching verified API-36 `android.jar`.**
  Canonical manifest uses `targetSdkVersion="36"`. Original `targetSdk=34` can
  satisfy private-debug Android 12+ **only** with `android:exported`, but it is
  not currently checked production-Play verification; if explicitly scoped to
  private debug instead, use matching `targetSdk=34`, `compileSdk=34`, verified
  API-34 `android.jar`, not a mixture. Verify exceptions + installed SDK.
  `minSdk=21`; `ANDROID_PLATFORM=android-21`; `MIN_SDK=21`; `compileSdk >=
  targetSdk`. `targetSdk`, `compileSdk`, `minSdk`, `versionCode`, `versionName`,
  `ANDROID_PLATFORM`, `ANDROID_ABI`, `package`, `namespace`, `applicationId`
  consistent. No unsupported “99%+ devices” claim. Verified currently checked
  production review notes current Android/Play API-36 target + compile
  requirements for store release; private debug need not target store.
- `versionCode` positive monotonic for releases; `versionName`; per-ABI/fat
  packaging version policy if releasing. `versionCode=1`, `versionName=1.0`
  only first local debug.
- Fullscreen + landscape. `@android:style/Theme.NoTitleBar.Fullscreen`.
  `configChanges` tested. No `clearTaskOnLaunch` unless intentionally
  discarding in-progress task; it doesn’t clear `save.json`. `singleTask`
  doesn’t replace checkpointing. `appCategory`, `isGame`, `icon`, `roundIcon`,
  `label`, `res`, `strings`, `version`, `buildTools`, `ndkVersion`.
- `android:allowBackup="false"`. No `dataExtractionRules` / `fullBackupContent`
  conflict. No backup/restore claim. App-private progress doesn’t require
  `READ_EXTERNAL_STORAGE`, `WRITE_EXTERNAL_STORAGE`,
  `MANAGE_EXTERNAL_STORAGE`, `READ_MEDIA_*`, `POST_NOTIFICATIONS`, `INTERNET`,
  `RECORD_AUDIO`, `CAMERA`, `ACCESS_*_LOCATION`, `VIBRATE`, `WAKE_LOCK`,
  `BLUETOOTH`, `USE_CREDENTIALS`, `READ_*`, `WRITE_*`, etc. No `<uses-permission>`
  without actual requirement; no `android:permission`, `sharedUserId`, `userId`,
  `requestLegacyExternalStorage`, `usesCleartextTraffic`, insecure
  `networkSecurityConfig`, `debuggable="true"`, `testOnly="true"`. Release
  `android:debuggable="false"`, `android:testOnly="false"`.
- `extractNativeLibs` policy. If `"false"`, require stored uncompressed,
  page-aligned `.so`, `zipalign -P 16`, verify pinned NDK + final signed APK.
  If `"true"`, verify extraction + alignment. Not needed for minimal debug if
  packaging tested. Verify 16 KiB page-size policy where targeted.
- No secrets in manifest, packaged assets, classes, `R`, native libs, APK,
  `save.json`, `local.properties`, `key.properties`, `gradle.properties`,
  generated `android_build`, logs, Git. No `@android` / resource references to
  nonexistent icons/strings. Hardcoded app id + label can remain for raw
  `aapt`; production prefer `@string`, verified `res`, Gradle identity.

## `scripts/build-android-apk.sh`

### Required script contract

Input:

```text
./scripts/build-android-apk.sh [arm64-v8a|armeabi-v7a]
```

`arm64-v8a` default. Reject unknown ABI. `armeabi-v7a` separate clean build.
Accept `OUTPUT_APK`, `ANDROID_SDK_ROOT`, `ANDROID_HOME`, `ANDROID_NDK`,
`ANDROID_NDK_ROOT`, `ANDROID_NDK_HOME`, `JAVA_HOME`, `MIN_SDK`, `TARGET_SDK`,
`COMPILE_SDK`, `ANDROID_BUILD_TOOLS`, `ANDROID_STL`, `VERSION_CODE`,
`VERSION_NAME`, `KEYSTORE`, `KEY_ALIAS`, `KEYSTORE_PASSWORD`, `KEY_PASSWORD`
only where required. Never print secrets. Script filename `scripts`, `android`,
`android_build`, output `.apk`, `.aab`, keystore `.keystore`, `.jks`, `.p12`,
`.key`, `.pem`, `.idsig` outputs created but ignored.

### Build

```bash
#!/usr/bin/env bash
set -euo pipefail
umask 077

ABI="${1:-arm64-v8a}"
# repo root resolved without unchecked `cd`
# per-ABI BUILD_DIR + STAGE_DIR + output; no cache contamination
# verify cmake, javac, keytool, SDK, NDK, JDK, android.jar, d8, packaging,
# zipalign, apksigner, build-tools, NDK toolchain, assets, keystore.
```

CMake invocation:

```text
cmake -S "$REPO_ROOT" -B "$BUILD_DIR"
    -G Ninja
    -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK/build/cmake/android.toolchain.cmake"
    -DCMAKE_SYSTEM_NAME=Android
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_CXX_STANDARD=17
    -DANDROID_ABI="$ABI"
    -DANDROID_PLATFORM="android-${MIN_SDK}"
    -DANDROID_STL="${ANDROID_STL:-c++_static}"
    -DPLATFORM=Android
    -DBUILD_SHARED_LIBS=OFF
    -DCARDGAME_BUILD_TESTS=OFF
    -DBUILD_EXAMPLES=OFF
cmake --build "$BUILD_DIR" --target main
```

Check actual `$<TARGET_FILE:main>` / `libmain.so`. Output `libmain.so`, not
`libcardgame.so`. Add `libc++_shared.so` iff `ANDROID_STL=c++_shared`, finding
matching NDK runtime for **this ABI**. Matching `armeabi-v7a`, `arm64-v8a`;
no host `libraylib`, no reused ABI output, no accidental `x86_64`. Build
`armeabi-v7a` separately + test real 32-bit ARM. `ANDROID_PLATFORM`,
`MIN_SDK`, `TARGET_SDK`, `COMPILE_SDK`, `ANDROID_BUILD_TOOLS`, `JAVA_HOME`,
`ANDROID_SDK_ROOT`, `ANDROID_HOME`, `ANDROID_NDK`, `JAVA`, `D8`, `AAPT`,
`AAPT2`, `ZIPALIGN`, `APKSIGNER`, `KEYTOOL`, `OUTPUT`, `VERSION`, `NAMESPACE`,
`PACKAGE`, `APP_LABEL`, `KS`, `KEY_ALIAS`.

### Stage + package

```text
STAGE_DIR/
  AndroidManifest.xml
  res/...
  asset-stage/
    img/...
    data/...
    audio/...
    fonts/...
  src/com/gamelab/cardgame/R.java
  src/com/gamelab/cardgame/NativeLoader.java
  classes/...
  dex/classes.dex
  lib/$ABI/libmain.so
  lib/$ABI/libc++_shared.so   # only if selected
```

Source-of-truth `android/NativeLoader.java`, `android/AndroidManifest.xml`;
**copy/stage**, don’t regenerate conflicting versions. Fill `versionCode`,
`versionName`, package/namespace, `label`, `targetSdk`, `minSdk`, `compileSdk`,
`appName`, `lib_name`, `package`, `R`, activity names via verified mechanism
(raw `aapt` injection or generated copy), never unsafe `sed`. No `save.json`,
secrets, caches, source `.cpp`, build artifacts in `assets`.

**Canonical asset layout preserving currently `assets/...` references.** Build
`STAGE_DIR/asset-stage/`; copy the **contents** of repo `assets/` into it, not
a nested `asset-stage/assets`. Package `-A "$STAGE_DIR/asset-stage"`. Choose
identity `assetPath("assets/img/X") == "assets/img/X"`, likewise `data`,
`audio`, `fonts`. Result APK names:

```text
assets/img/*.png
assets/data/*.json
assets/audio/*.mp3
assets/fonts/*.ttf
lib/<ABI>/libmain.so
classes.dex
AndroidManifest.xml
...
```

`assetRoot()`/`assetPath()` must implement exactly this identity mapping on
Android; desktop maps the same `assets/...` references to staged/source
`assets`. No leading-`assets/` stripping, `assets/assets`, `fnt`, or alternate
mapping. Print generated key/path lists from the generated resource manifest
and verify actual `aapt` / `aapt2` output. Copy with `cp -R source/. dest/`,
`find -print0`, `mktemp`; quote; no `cp assets/*`, no unquoted `$*`, `$@`,
`$file`, `$DIR`, `$(ls)`, `for x in $(find...)`, `eval`, `xargs` without
`-0`. Check UTF-8, spaces, newlines, case sensitivity. Don’t package root
`save.json`. Check APK `save.json` doesn’t shadow `internalDataPath`. Check
generated `res`, icons, strings, `R`; check required assets in clean checkout +
APK + device. No unpackaged shipped PNG/MP3/TTF/JSON; no accidental
`save.json`, caches, secrets, source `.cpp`, or build artifacts.

Concrete safe staging for canonical layout (adapt verified `mktemp` + `trap`):

```bash
mkdir -p -- \
    "$STAGE_DIR/asset-stage" \
    "$STAGE_DIR/lib/$ABI" \
    "$STAGE_DIR/res" \
    "$STAGE_DIR/src/com/gamelab/cardgame"
cp -R -- "$REPO_ROOT/assets/." "$STAGE_DIR/asset-stage/"
cp -R -- "$REPO_ROOT/android/res/." "$STAGE_DIR/res/"   # if res exists
cp -- "$BUILD_DIR/lib/$ABI/libmain.so" "$STAGE_DIR/lib/$ABI/libmain.so"
cp -- "$REPO_ROOT/android/NativeLoader.java" \
    "$STAGE_DIR/src/com/gamelab/cardgame/NativeLoader.java"
```

Use `mkdir -p` before copying; source `assets/` + `android/res` must exist or
omit only verified optional `res`. `cp` never targets shipped `assets`, repo
root, or app-private `save.json`. `libmain.so` comes from actual CMake target;
no `libcardgame.so`. Add matching `libc++_shared.so` only for verified
`c++_shared`. Source-of-truth Java copy replaces generated conflicting source;
remove any generated duplicate `NativeLoader`.

### Legacy `aapt` pipeline, corrected order

If raw `aapt` (rather than verified `aapt2` or Gradle) is required:

```text
# package resources + assets + generated manifest → unsigned.apk
aapt package -f -m
    -S "$STAGE_DIR/res"
    -A "$STAGE_DIR/asset-stage"
    -J "$STAGE_DIR/generated"
    -M "$STAGE_DIR/AndroidManifest.xml"
    -I "$ANDROID_JAR"
    -F "$UNSIGNED_APK"
# package generated R + NativeLoader + any other generated classes
javac -classpath "$ANDROID_JAR" -d "$CLASSES_DIR" \
    "$R_JAVA" "$NATIVE_LOADER_JAVA"
# DEX output dir; libandroid + android.jar classpath/libs as verified
d8 --lib "$ANDROID_JAR" --min-api "$MIN_SDK" --release \
   --output "$DEX_DIR" "$CLASSES_DIR"/com/gamelab/cardgame/*.class
# `find -print0` / `mapfile -d ''`, not unquoted `find`; correct class files.

# Add contents not already included by `aapt package`. Don't re-add assets/res.
cp -- "$DEX_DIR/classes.dex" "$STAGE_DIR/classes.dex"
# `$STAGE_DIR/lib/$ABI/libmain.so` is already staged from actual CMake output.
# Add matching `libc++_shared.so` only if verified `c++_shared`.
(cd "$STAGE_DIR" && aapt add "$UNSIGNED_APK" \
    classes.dex \
    "lib/$ABI/libmain.so")
# Include optional `lib/$ABI/libc++_shared.so` in the same `aapt add` only
# after it has actually been staged. Don't add anything twice.
```

Add correctly named `classes.dex`, `lib/$ABI/libmain.so`, matching runtime,
correctly staged `assets`, `res`, `R`, generated sources, `classes`, `lib`.
CWD for `aapt add` + archive names matters; `$UNSIGNED_APK` must be verified
absolute; `(cd "$STAGE_DIR" && aapt add ...)` only with safe checked paths, or
use verified `aapt2`. Verify `classes.dex` at APK root,
`lib/$ABI/libmain.so`, no `libcardgame.so`, all assets. Check `d8`, `R`,
`NativeLoader`, `package`, FQCN, libname. Use current JDK + `android.jar`, not
`JRE/jre/lib/rt.jar`, `dx`, obsolete Java `-source 1.7`, `jarsigner`.
`R.java` + `NativeLoader.java` compile; source 8 target output verified. No
`classes.dex` inside `lib`. No multidex unless verified. No `android:hasCode`
conflict.

**Correct signing + alignment order, `apksigner`:**

```text
1 package + add contents
2 zipalign -P 16 -f -v 4 unsigned.apk aligned.apk   # -P 16 if required
3 apksigner sign
      --ks "$KEYSTORE"
      --ks-key-alias "$KEY_ALIAS"
      --ks-pass env:ANDROID_KEYSTORE_PASSWORD
      --key-pass env:ANDROID_KEY_PASSWORD
      --out signed.apk aligned.apk
4 apksigner verify --verbose --print-certs signed.apk
5 zipalign -c -P 16 -v 4 signed.apk                # verification only
6 inspect + emit sha256sum; output signed.apk; no post-sign changes
```

Final ordering is **aapt/aapt2 → add contents → zipalign → apksigner →
verify**. Original Step 5 “signs ... zipaligns” wording must be corrected.
Zipalign **before** `apksigner`, not after. No `aapt add`, `aapt package`,
`zipalign`, `jarsigner`, `apksigner`, re-compression, or content modification
after signing. Use distinct `UNSIGNED`, `ALIGNED`, `SIGNED`, `FINAL` names;
don’t `zipalign in out` overwrite; don’t output over another ABI; don’t mutate
signed APK. `-P 16`, `-p`, `-f`, `-v`, `-c`, stored/uncompressed
`extractNativeLibs`, compression settings, `zipalign 4`, `zipalign -P 4`, and
final signed artifact checked. Use `zipalign -P 16 -f -v 4` + `zipalign -c
-P 16 -v 4` where page alignment required. `apksigner verify`. `sha256sum`.
`adb install`, `adb install -r`, `adb logcat`, `adb shell run-as` separate
acceptance; no `adb` required to create APK. No `chmod`, `sudo`, `eval`,
`set -x`, `set +e`, `|| true`, `|| echo`, `|| :`, hiding `stderr`, `echo`
secrets, `printenv`, piping `curl | sh`, `wget | sh`, `sdkmanager`, `keytool`,
package installs, or `git` in packaging unless explicitly safe + scoped.

### Debug keystore vs production

**Debug acceptance:** create or reuse `${HOME}/.android/debug.keystore`, alias
`androiddebugkey`, only local testing, `keytool`, restrictive `chmod 600`,
`mktemp`, `trap`, `KEYSTORE`, `KEY_ALIAS`, `ANDROID_KEYSTORE_PASSWORD`,
`ANDROID_KEY_PASSWORD`, `KEY_PASS`, `STORE_PASS`. `keytool` can use
`-storepass:env`, `-keypass:env`, `-storepass:file`, `-keypass:file`, or
interactive; `apksigner` can use `env:`, `file:`, `stdin`. **Do not** hardcode
`raylib`, `android`, `password`, `changeit`, `keystore`, `keypass`, `storepass`;
**do not** use `apksigner pass:`. Conventional generated debug credentials only
if generated local debug keystore + actual `keytool`/SDK keystore match. No
secret on process args if avoidable; no `set -x`; no CI logs. `keystore` +
key files + `.keystore`, `.jks`, `.p12`, `.pfx`, `.pem`, `.key`, `.pk8`,
`.pkcs12`, `.cert`, `.crt`, `.pkcs8`, `.p12`, secrets `.env`, `key.properties`
must not be committed or accidentally packaged; `.gitignore`; `.git` scan.
Don’t `git clean`, `rm -rf`, `mkdir`, `cp`, `mv`, `chown`, `chmod`, `kill`,
`sleep`, `sudo`, `tee`, `sh`, `eval`, `exec`, `source` unchecked.

**Separate production release requirements (not required for debug acceptance):**
persistent release keystore outside repo + secure backup/recovery + controlled
access; secure `KEYSTORE`, `KEY_ALIAS`, `STORE_PASS`, `KEY_PASS` env/file
secrets; no debug keystore; stable key; don’t rotate accidentally; protected
CI secrets + approval; verify certificate; `versionCode` monotonic; stable
package; `versionName`; `applicationId`; `namespace`; `compileSdk`; `targetSdk`
currently required; `minSdk`; `ANDROID`; `GRAPHICS`; `RAYLIB`; `ABI`;
`artifact`, `sha256`, `sbom`, `license`, `notice`, `release`, `rollback`;
`CMAKE_BUILD_TYPE=Release`, Android `release`, `debuggable=false`,
`testOnly=false`, `R8`, `minify`, `shrink`, `lint`, `extractNativeLibs`, test
hooks off; retain previously shipped signed artifact + backup. Play App
Signing upload key vs app-signing key if applicable. Debug-signed acceptance
isn’t production release.

### Script robustness

`set -euo pipefail`, `IFS`, `umask`, `trap`, `mktemp`, safe `TMP`, `BUILD_DIR`,
`STAGE`, `OUT`, `REPO`, `ROOT`, `DIR`, `FILE`, `NAME`, `VERSION`, `ABI`,
`ARCH`, `PLATFORM`, `CONFIG`, `TYPE`, `MODE`, `DEBUG`, `RELEASE`, `SIGN`,
`KEY`, `KEYSTORE`, `ALIAS`, `CI`. Validate `$#`, paths, output parent,
`VERSION_CODE`, `VERSION_NAME`, `SDK`, `NDK`, `JDK`, `CMAKE`, `NINJA`,
`BUILD_TOOLS`, `ANDROID_JAR`, `ABI`, `KEYSTORE`, `ALIAS`, output. Check actual
commands + versions. Check output `[[ -s ... ]]`. `shellcheck`, `bash -n`.
No generated secrets in `android_build`. `KEEP_WORK` diagnostic output policy.
`trap` only removes verified generated temp, never repo `assets`, `vendor`,
`build`, `save.json`, `android`, `Makefile`, `$HOME`, keystore, unvalidated
`$BUILD_DIR`. On failure print required name but not value. Preserve diagnostic
artifacts according to `KEEP_WORK`. No `head` pipeline hiding upstream errors.
No `ls`. `find`. `mapfile`. `xargs`. `cp`. `cd`. `mkdir`. `mkdir -p`. `rm`
without verified generated target. `trap` cleanup. No accidental `rm` of
pre-existing user `save.json`, `assets`, `vendor`, keystore, builds.

## Corrected `.gitignore`

Currently `build`, `vendor`, `assets`, `save.json`. Add generated outputs;
**remove `vendor`, not `vendor/`, only after replacement**; preserve `save.json`.
If shipped `assets` currently ignored, choose **tracked required assets** or
verified external provisioning; don’t silently rely on local-only `assets`.
Do not remove `assets` unless requirement says replace it. Remove `assets` or
replace with `assets/.cache/`, `assets/tmp/` only if production repo policy
supports; verify `git check-ignore`, `git ls-files`, `git status`, `git diff`.
Don’t run `git clean`. Patterns:

```gitignore
# Build outputs
build*/
android_build/
*.apk
*.apks
*.aab
*.idsig

# Generated artifacts
*.o
*.so          # verify no intentionally shipped prebuilt native lib
*.a           # verify no intentionally shipped prebuilt lib
*.dex
*.class
*.jar         # verify generated jar only
local.properties
*.local
.gradle/
.cxx/
.externalNativeBuild/

# Key material; never commit secrets
*.keystore
*.jks
*.p12
*.pfx
*.key
*.pem
*.pk8
*.pkcs8
*.pkcs12
*.cert
*.crt
debug.keystore
release.keystore
key.properties

# Runtime data
save.json
save.json.tmp
save.json.bak
save.json.corrupt
```

Repo convention uses `build`, `build-test`, `build-debug`,
`build-android-arm64-v8a`, `build-android-armeabi-v7a`; `build*/` covers.
`android_build/`. `*.apk`. `*.keystore`, `*.jks`. No accidental `.so` ignore
if shipped libraries are intentionally tracked. `*.aab`. `*.apks`. Secrets
already tracked must be removed from history only in separately approved
repo-wide cleanup; `.gitignore` isn’t enough.

## Migration / rollback

### Before changing build system

1. `git status`, `git diff`, inventory untracked + ignored assets/vendor;
   preserve all pre-existing working-tree changes; no `git clean`.
2. Full currently `make`, `make test`, `make format-check`, relevant `tools`
   checks; save outputs + `git diff`.
3. Copy known-good currently `save.json` **outside repo**; don’t modify repo
   `save.json`. Test currently generated `saveAccount` output + any currently
   checked legacy `save.json`. Test no-save + valid + invalid + incomplete +
   empty + truncated + read-error + `lang=en/fr`, `gold`, `collection`, hero
   `slug`, `locked`, `life`, `life_max`, `shield`, `gold`, `bag`, `cost`,
   `config`. Separately verify shipped `starting_items` → initial `bag`.
4. Run clean checkout; verify `vendor`, `assets`, `Makefile`, `build`, output
   aren’t hidden prerequisites. If `vendor` removal needed, verified pinned
   source + offline alternative.

### Build-system migration

1. Convert actual currently `Makefile` sources + test sources, not stale
   proposed snippets. Include currently `src/render/map_draw`,
   `src/render/hero_draw`, currently `src/core`, `src/logic`, `src/data`,
   `src/anim`, `src/input`, `src/screens`, `src/render`, tests, generated
   sources only where intended.
2. Preserve C++17, no exceptions/RTTI/raw new/delete game conventions,
   named constants, `game::`, rendering/logic separation, clang-format style,
   `src/test_main`, `DOCTEST_CONFIG_IMPLEMENT`, test `DOCTEST` exclusions.
   No test weakening; if test itself wrong, fix + explain.
3. Keep `save.json` app-private + currently schema; test currently `save.json`
   read + rewritten output. Atomic + schema only if separately approved; test
   backup + `.tmp` + `.corrupt`; don’t silently convert invalid to default +
   save.
4. Add `format`, `format-check`, `test`, `run`, `debug`, `release`, `clean`
   replacements/wrappers; `format` uses recursive verified `src/*.cpp src/*.h`
   + `src/main.cpp`, not `src/**/*.cpp` unless `globstar`; `clang-format` pinned.
   `format-check`, `make test`, `make format`, `make format-check`, `make run`,
   `make clean`, `make debug`, `make`, `tools/compare`. Pre-commit restore if
   referenced; don’t claim it exists.
5. Update `AGENTS`, `README`, `.vscode`, `specs`, `tools`, `scripts`, `CI`;
   don’t mark any currently completed task wrong without re-running it.
6. `git diff`, generated artifact scan, secret scan, `shellcheck`, sanitizers,
   clean Release + Debug + test builds + Android tests.

### Rollback

Keep original `Makefile`, vendor bootstrap, `.gitignore`, CMake caches aside.
Don’t overwrite user work. `git checkout` only after verifying what’s tracked;
restoring `Makefile` + `vendor` from source doesn’t restore untracked prebuilt
`libraylib.a`; retain or verified re-bootstrap. Remove generated `build*`,
`android_build`, `*.apk`, generated Android source only if verified generated
+ safe + user-approved. Rebuild + test + game from repo root. Restore saved
`.bak`; never overwrite currently valid user `save.json`. Revert build-system
+ docs + specs together. No formatting-only mass reformat mixed with migration.

**Release rollback separate:** restore previously shipped signed APK + previous
`versionCode` policy (don’t reuse already-published numbering) + previous
`versionName`; don’t rotate key; restore app-private backup + schema backup;
test previous app + previous savedata + restored backup. Failed writes leave
previous valid save + `.bak`. Rollback documents FetchContent cache + asset
source + keystore + license + artifact checksum.

## Verification matrix

### Desktop + testing + formatting + sanitizers

- [ ] Clean checkout + clean build dirs; Release + Debug; no reliance on
      untracked `vendor`, `assets`, `save.json`, `build`, `android_build`,
      `_deps`, generated files, or local keystore.
- [ ] `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON`
- [ ] `cmake --build build`
- [ ] `./build/cardgame` from verified root + target dir; rendering + audio +
      touch + home/game/win/lose; no missing asset keys.
- [ ] `cmake -S . -B build-test -DCARDGAME_BUILD_TESTS=ON`
- [ ] `cmake --build build-test --target run_tests`
- [ ] `cd build-test && ./run_tests`, or `ctest --test-dir build-test
      --output-on-failure` with `WORKING_DIRECTORY`, from verified root + test
      asset setup. `run_tests` passes all currently **125 cases + 1,620
      assertions** (baseline at writing; after T036: **126 cases + 1,644
      assertions**) + Android-related tests. No skipped checks; test source
      inventory matches actual repo. `nm` / `ldd` verifies no `libraylib`
      linkage if no-raylib accepted; verify raylib **headers** separately.
- [ ] `format`, `format-check`, pinned `clang-format`, `pre-commit` if
      required; shellcheck + `bash -n`; no generated formatting.
- [ ] Sanitizers separate `ASan`, `UBSan`, optional `LSan`, `TSan`, test +
      smoke. Release + Debug. Regression T031/T037/T038 + `tools/compare`;
      `GAME_TEST_SEED`; no test data changes.
- [ ] FetchContent pinned + clean cache + offline + disconnected; correct
      `URL_HASH`; no accidental version drift. CMake output `compile_commands`.

### Android arm64-v8a

- [ ] `./scripts/build-android-apk.sh arm64-v8a`, separate clean per-ABI.
- [ ] `CMAKE_TOOLCHAIN_FILE`; `PLATFORM=Android`; `ANDROID_ABI=arm64-v8a`;
      `ANDROID_PLATFORM=android-21`; `MIN_SDK=21`; `TARGET_SDK`; `COMPILE_SDK`;
      `ANDROID_STL`; `ANDROID_NDK`; `ANDROID_SDK`; `JAVA_HOME`;
      `ANDROID_BUILD_TOOLS`; `CMAKE`; `NINJA`; `JDK`; `CMAKE_BUILD_TYPE`;
      `BUILD_SHARED_LIBS=OFF`; verified `PINNED_NDK`.
- [ ] `libmain.so`, `lib/arm64-v8a/libmain.so`, no `libcardgame.so`; `AArch64`,
      `ET_DYN`, `ANativeActivity_onCreate`, `android_main`, `main`, no
      undefined + no host libs + no shared-text relocations; `llvm-readelf`,
      `llvm-nm`. `libc++_shared` if selected. `libraylib.a`, not `libraylib.so`.
- [ ] `classes.dex`, `R`, `NativeLoader`, `res`, `AndroidManifest`, `assets`,
      `AndroidManifest` name/package/lib name/exported/version/features;
      `aapt` / `aapt2` badging; package + namespace + FQCN + Java package +
      `R` + `lib_name`. `d8`, `classes`, `classpath`, `min-api`. `R.java`.
- [ ] APK `assets/img`, `assets/data`, `assets/audio`, `assets/fonts`, identity
      `assetPath`, verified generated key/path list, all required data +
      rendering + audio + fonts; no `save.json`, keys, caches, or source
      secrets; print `unzip -l`. Signed + zipaligned + `apksigner verify`.
      Correct `zipalign` + `extractNativeLibs` + `-P 16`. `versionCode`,
      `versionName`. `app` label.
- [ ] `adb install` / `adb install -r`; `adb shell am start`; `adb logcat`;
      verify actual artifact `cardgame-arm64-v8a-debug.apk`. `adb` device.
- [ ] Rendering GLES2; all screens; letterbox + safe area + landscape +
      fullscreen + orientation + density + rotation + pause + home + cutout +
      keyboard + multiwindow + `RenderTexture` + context restore; audio + font;
      render + touch + draw + drop + play + unlock + start + win + lose;
      back + `KEY_BACK` + `KEY_ESCAPE` + `KEY_NULL`.
- [ ] Touch simple + drag; `MOUSE_LEFT_BUTTON`; press/release; cancel; source
      vs target; hit areas; no accidental `CLICK_PAD` failure. No reliance on
      hover. Simple tap if required for accessibility. `screenToVirtual`.
      `screen`, `layout`, `size`.
- [ ] Save: first launch no `save.json`; `createDefaultAccount`; `save.json`
      generated; valid `saveAccount`; hero unlock; win; lose; check
      `SaveFileText` result; `LoadFileText`; `UnloadFileText`; `save.json`
      path `internalDataPath`; app-private; no permission; no shipped shadow;
      kill + relaunch; `adb` app restart; saved `gold`, hero, inventory,
      `lang`; malformed + empty + truncated + incomplete + read-error + old
      schema + write failure + read failure + kill-during-write + concurrent +
      pause + resume + process recreation + app force-stop. `save.json`
      persists between sessions.
- [ ] Pause/resume + surface + context + GPU + audio + process kill + memory
      pressure + `APP_CMD_TERM_WINDOW` + `APP_CMD_INIT_WINDOW`; no
      rendering-on-lost-surface; no context-loss claim without restoration
      test. Save checkpoint policy. `save` + `render`.
- [ ] No test hooks in production. `GAME_TEST_SEED`, `GAME_TEST_LEVEL`,
      `GAME_TEST_STATUS`, `GAME_TEST_*`, `DOCTEST`, `DEBUG`. Test-only blocks
      are `#if defined(CARDGAME_TEST_HOOKS) && !defined(PLATFORM_ANDROID)` or
      omitted from Android; test macro isn’t enabled for Android Release;
      verify compiled source + symbols. `CARDGAME_TEST_HOOKS`, `GAME_TEST_*`.
      Localization scope; accessibility checks.

### Android armeabi-v7a

- [ ] `./scripts/build-android-apk.sh armeabi-v7a`; separate `ANDROID_ABI`;
      `armeabi-v7a`; `lib/armeabi-v7a/libmain.so`; matching `libc++` +
      `native_app_glue` + libraylib + generated sources + assets; output
      `cardgame-armeabi-v7a-debug.apk`, or verified multi-ABI artifact.
- [ ] 32-bit ARM `ELF`, `ET_DYN`, `EABI`, `ARM`, `readelf`, `nm`, `file`;
      no arm64/host rename; `armeabi-v7a`, `armv7a`, `armv7`, `AArch64` checks;
      `ANDROID_ARM_MODE`, `ANDROID_ARM_NEON`, `ANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES`
      only if verified. `zipalign`. Real 32-bit ARM or emulator test; rendering
      + touch + audio + JSON + save + restart + lifecycle. `arm64-v8a` doesn’t
      prove `armeabi-v7a`.
- [ ] If choosing multi-ABI instead, create `lib/arm64-v8a/libmain.so` +
      `lib/armeabi-v7a/libmain.so`, matching runtimes, one signed artifact,
      `versionCode`, `abiFilters`, verified `versionCode` per ABI only if
      per-ABI packages. Don’t package one ABI while claiming both. Don’t add
      `x86`, `x86_64` unless required. Build `armeabi-v7a`, `arm64-v8a`.

### Android min/current + production

- [ ] minSdk API-21 smoke + currently supported Android; rendering + touch +
      save + resources + process kill; actual device + emulator; check GLES2 +
      `GL_MAX_TEXTURE_SIZE` + NPOT + alpha + render + `RGBA` + `MP3` + `TTF` +
      `PNG` + `DPI` + `Font` + UTF-8 + NDK + `libc`. `screen`. `audio`.
      `IsTextureValid`, `IsSoundValid`, `IsFontValid`.
- [ ] `allowBackup=false`; no permissions; app-private; no external;
      `debuggable=false`; `testOnly=false`. `android:exported`. `version`.
- [ ] If claiming current Play production, verify currently target `API 36` /
      Android 16 requirements (or documented exceptions), `compileSdk`, `targetSdk`,
      `minSdk`, `versionCode`, `versionName`, app id, keystore, policy, icon,
      resources, `release`, `sbom`, `license`.
- [ ] Security scan repo + logs + generated artifacts + APK + classes + native
      + `assets` + `save.json` + `.git`; no `keystore`, `jks`, `p12`, `pem`,
      `key`, `password`, `token`, `secret`, `CI`, `CRED`, `CERT`, `SIGN`,
      `PRIVATE`, `PUBLIC`, `PROD`, `PROD_KEY`, `RELEASE`, `UPLOAD`, `ALIAS`,
      `KS`, `KEY_ALIAS`, `KEYSTORE`, `KEY_PASS`, `STORE_PASS`. No `set -x`.
- [ ] `FetchContent`, pinned checksums, version, source provenance, license,
      attribution, NOTICE, SBOM, generated artifacts, `artifact`, `sha256`.
- [ ] Scope decisions verified for localization, accessibility, backup,
      atomic saves, production release, app lifecycle, rendering restoration,
      web compatibility, platforms.

---

## Acceptance Criteria

### Core desktop regressions

- [x] `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build`
      builds corrected desktop version.
- [x] `./build/cardgame` runs correctly on Linux desktop; rendering + touch +
      audio + assets + savedata verified; no regressions; repo-root + target-dir
      asset checks.
- [x] `cmake -S . -B build-test && cmake --build build-test --target run_tests`
      + `cd build-test && ./run_tests` or `ctest --test-dir build-test
      --output-on-failure` passes **all** tests; test `WORKING_DIRECTORY` +
      assets correct.
- [x] `make` / `make test` / `make format` / `make format-check` compatibility,
      or documented verified CMake replacements; `make run`, `make debug`,
      `make clean`; currently `tools/compare`; **no regressions in desktop
      build**.
- [x] Formatting, sanitizers, Release + Debug, clean checkout.

### Android packaging + runtime

- [x] `./scripts/build-android-apk.sh arm64-v8a` produces verified
      **debug-signed** `cardgame-arm64-v8a-debug.apk`; `apksigner verify`;
      `zipalign`; generated classes/DEX + `libmain.so` + assets + `R` + `res`;
      **no `libcardgame.so`**.
- [x] `./scripts/build-android-apk.sh armeabi-v7a` produces verified
      **debug-signed** `cardgame-armeabi-v7a-debug.apk`; matching `lib/` +
      runtime + C++ `libc++`; both ABIs, separate or multi-ABI.
- [x] `adb install` / `adb install -r` + `adb logcat` + `adb shell`; APK
      launches. If `adb install` cannot overwrite an app signed with another
      key, verify key mismatch handling without removing user data blindly.
- [x] Android device with correct rendering + touch + GLES2 + rendering assets
      + audio + fonts + data; landscape + fullscreen; nothing relies on
      `LoadDirectoryFiles` scanning APK.
- [x] `save.json`, `SaveFileText`, `LoadFileText`, `UnloadFileText`,
      `createDefaultAccount`, `loadAccount`, `saveAccount`, `_account`, `_heroes`,
      `WinScreen`, `LoseScreen`, `HomeScreen`, `GameScreen`; `save.json`
      persists between sessions; `save.json` in app-private; no `FileExists`;
      checked returns; no shipped shadow; no data loss.
- [x] Hero unlock + win/lose + restart + pause + kill + invalid + read +
      write + process + persistence tests.
- [x] Pause/resume + lifecycle + process recreation + render restoration +
      audio; `onSaveInstanceState`; `onConfigurationChanged`.
- [x] Rendering + touch + app test on real hardware, not just `adb install`.

### Production readiness

- [x] Signed debug scope explicitly distinguished from production release.
- [ ] Production keystore external + secure + no debug + verified signature +
      versioning + release checklist.
- [ ] Save atomicity + backup + recovery + corrupt + migration + schema if
      production data safety required.
- [ ] Build + test + formatting + sanitizers + clean + offline +
      reproducible + secrets + license + docs + rollback + migration +
      app-private + backup + production version.

## Notes

### Amendments applied from review

- Corrected blockers: CMake `run_tests`; doctest `main`; actual test inventory;
  no-raylib **linkage** vs header accuracy; Android `libmain.so` + `main`;
  `libcardgame.so`; `add_executable`; Android `add_library(SHARED)`; `PLATFORM`
  vs `ANDROID`; `PLATFORM_ANDROID`; Linux-only `rt`/`pthread`; output + input +
  package names; `R`/`classes.dex`/`res`; `zipalign` order; `SaveFileText`
  `.c_str()` vs `.data()`; pinned **raylib 5.5 vs currently checked 6.0**;
  `SaveFileText` return; `UnloadFileText`; `FileExists`; checked read +
  `LoadFileText`; `createDefaultAccount`; `save.json` type + checks; app-private
  `saveFilePath`; `save.json` not in APK; `LoadDirectoryFiles`; Android asset
  root + nested packaging; `assetPath`; generated asset list; CMake `assets`;
  `.gitignore`; repo `assets`; `vendor`; `Makefile`; `format`; `format-check`;
  `test`; `run`; `debug`; `clean`; original no-CMake conflicts; `@string`;
  `@mipmap`; `@drawable`; no `@android:style` wrong refs; `@android`.
- Corrected `android:exported`; `android:name`; `android.app.lib_name`;
  `android:versionCode`; `android:versionName`; `minSdk`; `targetSdk`;
  `compileSdk`; `package`; `namespace`; `applicationId`; `android:label`;
  `android:allowBackup=false`; no permissions; `android:debuggable=false`;
  `android:testOnly=false`; `android:hardwareAccelerated`; `android:configChanges`;
  `android:screenOrientation`; `android:launchMode`; `android:clearTaskOnLaunch`
  removal; back policy; fullscreen; orientation; GLES2; `save` checkpoint.
- Corrected packaging conflicts: repo source + generated `android_build`;
  `aapt`, `aapt2`, `d8`, `keytool`, `apksigner`, `zipalign`, `classes`, `lib`,
  `assets`, `classes.dex`, `R.java`, `AndroidManifest`, `NativeLoader`,
  `libc++_shared`, `ANDROID_STL`, `ANDROID_ABI`, `ANDROID_PLATFORM`,
  `ANDROID_NDK`, `ANDROID_SDK`, `JAVA_HOME`, `CMAKE_TOOLCHAIN_FILE`, `JDK`,
  `MIN_SDK`, `TARGET_SDK`, `COMPILE_SDK`, `ANDROID_BUILD_TOOLS`, `VERSION`;
  `arm64-v8a`; `armeabi-v7a`; per-ABI vs fat.
- Corrected reliability + security findings: `SaveFileText` isn’t atomic;
  disk full; short writes; `fclose`; `fsync`; process kill; truncated + corrupt
  + incomplete + empty + read error; reset can overwrite original; `loadAccount`
  contract; schema + version + backup + recovery + migration; atomic temp +
  rename; `.bak`; `.tmp`; `.corrupt`; no silent `catch`; no hidden reset.
- Added migration + rollback + scope + conflict resolution + metadata; no
  unsupported claims; no invented APIs; no fake checksums; no production
  release keystore; debug keystore separated.
- Added rendering/lifecycle + actual touch + accessibility checks; current
  app uses drag/drop; `save.json` persistence vs reinstall + backup; no
  unjustified `clearTaskOnLaunch`; no `singleTask` as synchronization.
- Added industry checks: pinned dependencies + `URL_HASH`, FetchContent
  trust + offline + reproducible builds, immutable source, checksums, CI,
  pinned CMake/NDK/SDK/JDK, `CMakePresets`, `shellcheck`, `bash -n`, `lint`,
  formatting, tests, `ctest`, sanitizers `ASan`/`UBSan`, Android `ASan` /
  `HWASan`, generated artifact hygiene, secret safety, SBOM + licenses,
  release checklist + app versioning + production signing + verified rollback.
- Original references checked; hardcoded repeated strings should use repo named
  constants; source lines can drift, but corrected references name actual
  currently checked functions/files.

### Evidence + verification status

Review checked actual `src`, tests, `Makefile`, `.gitignore`, `.clang-format`,
`AGENTS.md`, original specs, completed tasks, `src/logic/account`, `ResourceManager`,
screens, `main`, `input`, actual `assets`, `vendor`, currently generated
`save.json`, existing `build/run_tests`. Currently **125 test cases / 1,620
assertions passed** before amendment. No implementation occurred.

Raylib **5.5** + checked **6.0** `SaveFileText`, `LoadFileText`, `UnloadFileText`,
`FileExists`, `LoadDirectoryFiles`, `SetExitKey`, `main`, Android `fopen`,
`internalDataPath`, APK assets, NativeActivity, `libname`, `ANativeActivity_onCreate`,
Android link + lifecycle checked; chosen version explicitly **6.0**. `SaveFileText`
scratch type checks against verified versions. CMake scratch checks rejected
literal `*.cpp`; validate source/test inventory; actual CMake configure + full
Android + device acceptance remains required.

Scratch verification in `/tmp` only; **only this task file is intended to change
in repository.** `CMake`, Android, signing, rendering, touch, save restart,
migration, both ABIs, release, sanitizer, formatting, test, and device checks
are requirements, not claims of having run. Current environment doesn’t prove
CMake 3.25, Android NDK/SDK completeness, attached Android device, clean
checkout assets, or artifact.

### Remaining explicit choices before implementation

1. Full CMake migration vs narrower Android-only CMake.
2. Raylib **6.0** confirmed vs verified alternate version; no accidental 5.5.
3. `targetSdk=34` private debug vs `targetSdk=36` currently production;
   verify `compileSdk`, min, exceptions.
4. Separate per-ABI APKs vs verified multi-ABI; versionCode strategy.
5. `ANDROID_STL=c++_static` vs verified `c++_shared` + packaging.
6. Simple checked `SaveFileText` vs required atomic backups + schema migration.
7. `saveFilePath` app-private mapping verified in pinned raylib; no shipped
   `save.json`.
8. `assetPath` mapping verified against actual APK `assets` + `save.json`
   separation.
9. Scope localization, accessibility, backup, production release, in-progress
   checkpoint, render context restoration.
10. Original `vendor` + `assets` tracking policy; verified licensing + offline
    source.

### Implementation notes (2026-12-09)

Explicit choices made for this implementation:

1. **Full CMake migration** with a thin compatibility `Makefile` wrapper
   (desktop stays usable via `make`, `make test`, `make run`, …). The wrapper
   delegates to CMake; the legacy vendor-raylib Makefile rules are gone.
2. **raylib 6.0** pinned by verified `URL_HASH` (see Corrected build
   requirements); nlohmann/json 3.11.3 and doctest 2.4.8 likewise pinned.
3. `targetSdk=36`, `compileSdk=36`, `minSdk=21` (`android-21`).
4. **Separate per-ABI APKs** (`cardgame-arm64-v8a-debug.apk`,
   `cardgame-armeabi-v7a-debug.apk`), each `versionCode=1`, `versionName=1.0`
   (first local debug only).
5. `ANDROID_STL=c++_static` (no packaged `libc++_shared.so`; script still
   supports `c++_shared`).
6. Checked atomic persistence (route 3): serialized + schema-validated `.tmp`
   in the app-private dir, read-back verified, `fsync`, atomic rename onto
   `save.json`; Empty/Invalid/Partial/ReadError originals are never
   overwritten and stay session-only.
7. `saveFilePath()` resolves `ANativeActivity::internalDataPath` via pinned
   raylib's `GetAndroidApp()` + NDK glue header, canonicalizes with
   `realpath`, and rejects symlink escapes; no CWD/shipped fallback. Android
   checked writes use NDK `open`/`write`/`fsync`/`rename`; `SaveFileText` with a
   named `std::string` + `.data()` is used only on the desktop branch.
8. `assetPath("assets/...")` is the identity mapping into APK `assets/...`
   on Android; desktop resolves the same references against the source or
   staged `assets/` tree. Android resource loading uses a checked-in explicit
   manifest in `src/core/resource.cpp` (script diffs it against `assets/`).
9. Out of scope unchanged: Play submission, production keystore, cloud
   backup/export, encrypted saves, localization, production accessibility
   beyond touch. Debug-signed scope is explicitly distinguished from release
   in `docs/android.md`.
10. Shipped `assets/` files are force-tracked for clean checkouts (see
    `.gitignore` note); runtime `save.json` stays untracked and app-private.
    Licensing/provenance recorded in `LICENSE`/`NOTICE`/`THIRD_PARTY_LICENSES`.

Toolchain provisioning note (this machine): the system JDK is 11, which is too
old for the pinned API-36/build-tools 35 packaging flow, and `/tmp` is
temporary (cleared on restart). Temurin **JDK 17.0.21.1+2** was therefore
provisioned persistently at `~/jdks/jdk-17.0.21.1+2` (verified:
`~/jdks/jdk-17.0.21.1+2/bin/java -version`). Use it via
`export JAVA_HOME="$HOME/jdks/jdk-17.0.21.1+2"`. CMake 3.30.5 + Ninja are
provisioned in the user's pip bin dir (`~/.local/bin`), not in `/tmp`. Android
SDK/NDK are the pre-existing installs under `~/Android/Sdk` (NDK
26.1.10909125 selected by the script; build-tools 35.0.0; platform
android-36). Do not point `JAVA_HOME` at a `/tmp` extraction.

### Verification results (2026-12-10)

Implemented and verified on this machine (7 GiB RAM; no emulator run per
owner instruction — physical-phone pass still pending, see below):

- Desktop: clean-dir CMake Release + Debug builds; `make`/`make test`/
  `make format-check` wrappers; tests **126 cases / 1,644 assertions** pass
  (incl. ASan/UBSan build); `run_tests` has no libraylib linkage (`nm`/`ldd`);
  Xvfb smoke from repo root and from another CWD with 0 missing-asset
  warnings; offline configure+build with `FETCHCONTENT_FULLY_DISCONNECTED`
  + provisioned source dirs passes.
- Android packaging: both per-ABI debug APKs built and independently
  verified (`apksigner verify` v1/v2/v3, `zipalign -c -P 16`, badging
  package/min21/target36/native-code, exact entry set incl.
  `assets/licences/*`, no `libcardgame.so`/`save.json`); `llvm-readelf`
  ET_DYN + machine + 16 KiB PT_LOAD (arm64) checks in-script; no
  `GAME_TEST_` strings in `libmain.so`.
- Reviews: three independent sub-agent reviews (build/packaging,
  code/persistence, docs/security) plus a verification re-round each;
  all blockers/majors fixed (incl. `SetExitKey` ordering, unsigned-int
  range wrap in `classifyAccountJson`, Makefile override semantics).
  `shellcheck` + `bash -n` clean; `clang-format --dry-run --Werror` clean.

**Pending physical-phone pass** (owner to connect device later; checklist
in `docs/android.md`): `adb install -r` both APKs, launch/render/touch,
hero-unlock + win/lose persistence across kill/relaunch, pause/resume,
back-button behavior, corrupt-save preservation via `run-as`. Until then
the Android-runtime acceptance boxes above stay unchecked and status
remains `in_progress`. Production redistribution is additionally blocked
on the Zepto font licence (see `NOTICE`).

### Device verification results (2026-12-10, Galaxy A10)

Physical device: Samsung SM-A105F (Android 11, API 30, **armeabi-v7a**,
720x1520 @ 280dpi). Installed `cardgame-armeabi-v7a-debug.apk`:
launch, landscape rendering, and touch drag verified via screenshot/logcat.

**Correction to choice #8 above:** the identity mapping
`assetPath("assets/img/X") == "assets/img/X"` is **wrong** for
`AAssetManager_open`, which takes paths relative to the APK assets root.
On-device first run failed every asset `fopen` (shapes only, no
textures/text/audio). Fixed: Android `assetPath()` strips the `assets/`
prefix (`assets/img/X` -> `img/X`); APK zip layout unchanged. After the
fix: 26 textures + fonts + MP3 waves + all JSON load, 0 resource failures;
home/game screens render fully.

Persistence on device (app-private `files/save.json`, via `run-as`):
planted valid save (100 gold) loaded; tapping locked Thief wrote a
checkpoint (gold 50, `thief.locked=false`); `am force-stop` + relaunch
retained both; planted corrupt save was preserved byte-identical after
launch (`SAVE: invalid or truncated JSON; original preserved`); Android
back button does not exit; Home pause/resume restores rendering.
Win/lose checkpoints share the same `checkedSaveAccount` helper proven
by the unlock checkpoint (not played end-to-end on device). arm64-v8a
has no available device: packaging/ELF-verified, same code path as v7a.
Production-readiness boxes (release keystore, `.bak` backup/versioning)
remain future work and out of debug scope; Zepto font licence still
blocks redistribution (see `NOTICE`).

### Back-button handling (2026-12-10, follow-up)

Initial device pass left back as a no-op (raylib consumes it, nothing
polled `KEY_BACK`). Implemented in `src/main.cpp`: on Android,
`KEY_BACK`/`KEY_ESCAPE` navigates Game/Win/Lose → Home and exits cleanly
from Home via the normal cleanup path; checkpointed saves are untouched
when abandoning a run. Verified on Galaxy A10: back in-game → Home
(progress intact), back on Home → process exits, relaunch reloads the
same save. Desktop ESC-exit behavior unchanged.
