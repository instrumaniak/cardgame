# Android edition

T036 ships a fullscreen, debug-signed APK per ABI; T040 turned the shared
540x960 design canvas portrait on both Android and desktop (previously
960x540 landscape, and the desktop initial window changed with it). The
build system migrated to CMake with a thin `Makefile` compatibility wrapper.

## Toolchain

Versions below are **verified on this machine**; the script auto-selects the
highest installed NDK/build-tools/CMake when the corresponding env var is
unset and warns when they differ from the verified defaults — pin them via
env vars for fully reproducible builds elsewhere.

| Tool | Version / location |
|---|---|
| CMake | 3.25+ (verified 3.30.5 via `~/.local/bin/cmake`) |
| Ninja | any recent (`~/.local/bin/ninja` or SDK `cmake/<ver>/bin/ninja`) |
| JDK | **17** (`JAVA_HOME`; system JDK 11 is too old for build-tools 35; the script asserts javac ≥ 17 and aligns `java` with it) |
| Android SDK | `ANDROID_HOME`/`ANDROID_SDK_ROOT`, platform `android-36`, build-tools `35.0.0` (verified default) |
| Android NDK | 26.1.10909125 (verified default; script auto-selects highest installed, warns on mismatch) |
| raylib | 6.0 (FetchContent, verified SHA256 — see `CMakeLists.txt`) |
| nlohmann/json | 3.11.3 (FetchContent hash-pinned, or system package at exactly 3.11.3) |
| doctest | 2.4.8 (tests only) |

On this machine the Temurin JDK 17 is installed persistently at
`~/jdks/jdk-17.0.21.1+2` (never under `/tmp`, which is cleared on restart):

```bash
export JAVA_HOME="$HOME/jdks/jdk-17.0.21.1+2"
export PATH="$HOME/.local/bin:$PATH"   # cmake, ninja, clang-format
```

The packaging script auto-discovers `~/jdks/jdk-17*` when `JAVA_HOME` is
unset.

## Build

```bash
./scripts/build-android-apk.sh                # arm64-v8a (default)
./scripts/build-android-apk.sh armeabi-v7a    # separate per-ABI build
```

Outputs `dist/cardgame-<ABI>-debug.apk` (git-ignored; override with
`OUTPUT_APK=`), prints its
SHA-256. Pipeline (order matters): CMake `main` target → `lib/<ABI>/libmain.so`
→ stage `assets/` contents to APK `assets/` → `aapt package` (resources +
`res/values/strings.xml` + generated `R.java`) → `javac` (source 8) → `d8`
(`--min-api 21`) → `aapt add classes.dex lib/<ABI>/libmain.so` → `zipalign -P 16`
→ `apksigner sign` (debug keystore `~/.android/debug.keystore`, alias
`androiddebugkey`) → `apksigner verify` + `zipalign -c` + badging/entry checks.

Key env overrides: `MIN_SDK=21 TARGET_SDK=36 COMPILE_SDK=36 VERSION_CODE=1
VERSION_NAME=1.0 ANDROID_STL=c++_static ANDROID_BUILD_TOOLS=35.0.0
OUTPUT_APK=... KEYSTORE=... KEEP_WORK=1`.

App identity: package `com.dropvolunteer.cardgame`, activity
`.NativeLoader` (`android.app.NativeActivity`, `System.loadLibrary("main")`),
`android.app.lib_name=main`, `allowBackup=false`, no permissions,
portrait + fullscreen theme with `appCategory="game"` (claims the Android 16
game exemption so the portrait lock holds on ≥600dp screens at
`targetSdkVersion=36`), `exported=true` on the launcher only. The
checked-in manifest is production-shaped (`debuggable=false`); the packaging
script flips `debuggable` to `true` only in its staged copy so local
`adb`/`run-as` debugging works on the debug-signed artifact.

## Desktop (unchanged workflows)

```bash
make                 # CMake Release build -> build/cardgame (+ staged assets)
make test            # build-test/run_tests (178 cases / 11,234 assertions)
make run             # build + run from repo root
make debug           # build-debug (Debug)
make format          # clang-format -i over src/**/*.{cpp,h}
make format-check    # --dry-run --Werror
make clean           # removes generated build*/ + dist/
```

Pure CMake equivalents: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release &&
cmake --build build`, `cmake -S . -B build-test -DCARDGAME_BUILD_TESTS=ON &&
cmake --build build-test --target run_tests`, then
`ctest --test-dir build-test --output-on-failure` (CTest runs `run_tests`
with the repo root as working directory, so `assets/` resolves), and
`cmake --build build --target format-check`. Presets (Android presets
require the `ANDROID_NDK` env var):

```bash
cmake --preset desktop
cmake --preset desktop-test
cmake --preset android-arm64-v8a
cmake --preset android-armeabi-v7a
```

Offline/reproducible: point FetchContent at provisioned sources, e.g.
`-DFETCHCONTENT_SOURCE_DIR_RAYLIB=<src> -DFETCHCONTENT_SOURCE_DIR_JSON=<src>
-DFETCHCONTENT_SOURCE_DIR_DOCTEST=<src> -DFETCHCONTENT_FULLY_DISCONNECTED=ON`.

## Runtime behaviour

- **Assets**: APK entries are `assets/img|fonts|data/...`, read through
  raylib's Android fopen wrapper. `AAssetManager_open` takes paths relative
  to the assets root, so Android `assetPath("assets/img/X")` -> `"img/X"`
  (verified on device: prefixed paths fail every `fopen`). `ResourceManager`
  uses a checked-in explicit manifest for textures/fonts (no
  `LoadDirectoryFiles` on Android — APK assets are not directories); the
  packaging script diffs that manifest against `assets/` and rejects
  duplicates/unlisted files. There are **no audio assets** (T046): the
  eight SFX are synthesized in-process at load (`src/logic/sfx_synth.cpp`,
  see `docs/audio.md`) and the APK carries no `assets/audio/*` entries.
  Missing file resources degrade to empty textures/fonts with a
  `LOG_WARNING`, never an assert/`end()` deref.
- **Save data**: `saveFilePath()` = canonical `internalDataPath/save.json`
  (app-private, no permission, never packaged, never CWD). Checked loader
  states: Missing → default account; Valid → loaded; Empty/Invalid/Partial/
  ReadError → session-only default, original preserved and never overwritten.
  Writes serialize + validate fully, write `save.json.tmp` in the same dir
  (Android: NDK `open`/`write`/`fsync`; desktop: `SaveFileText` with a named
  `std::string` + `.data()`), read back + schema-check, then atomic `rename`.
  Hero-unlock rolls back on write failure; win/lose gold is session-only
  until a later checkpoint succeeds. Checkpoints are hero unlock and
  win/lose only — an in-progress run is **not** checkpointed on pause.
- **Lifecycle**: pinned raylib 6.0 owns `APP_CMD_*` handling (surface
  init/term, focus, context rebind retaining GPU resources). The main loop
  never renders when the window size is ≤ 0; it polls input events instead
  (this is what lets surface/config changes be processed). `dt` is clamped
  to 50 ms. Back handling (raylib consumes back/menu at the input callback
  so the OS never sees it; `SetExitKey(KEY_NULL)` stops ESC auto-exit, then
  the main loop polls `KEY_BACK`): **Game/Win/Lose → Home** (run abandoned,
  checkpointed progress untouched), **Home → clean exit** through the
  normal cleanup path. Verified on device (Galaxy A10).
- **Touch**: raylib maps touch to mouse (`MOUSE_LEFT_BUTTON` + press/release);
  existing drag/drop and click handling work unchanged through
  `layout.screenToVirtual()`.
- **Test hooks**: `GAME_TEST_SEED/LEVEL/STATUS` are compiled only into the
  desktop binary (`CARDGAME_TEST_HOOKS`, `#if !defined(PLATFORM_ANDROID)`).
  `strings libmain.so | grep GAME_TEST_` is empty (verified by the script).

## Device / emulator test

```bash
adb devices
adb install -r dist/cardgame-arm64-v8a-debug.apk
adb shell am start -n com.dropvolunteer.cardgame/.NativeLoader
adb logcat | grep -E "SAVE|RESOURCE"   # persistence + asset diagnostics
adb shell run-as com.dropvolunteer.cardgame ls files   # debuggable debug APK
```

Check on a real device (both ABIs where possible): first launch creates the
default account, hero unlock persists across kill + relaunch, a win and a
loss each persist gold, pause/resume keep rendering and the portrait lock
holds when the phone is rotated, back
navigates Game/Win/Lose → Home and exits cleanly from Home, corrupt
`save.json` (planted via `run-as`) is preserved untouched.
If install fails with a signature mismatch, uninstall the differently-signed
build first (`adb uninstall`) — never clear user data blindly.

> **Status:** verified on a physical **armeabi-v7a** phone (Galaxy A10,
> Android 11) — install/launch, full rendering (textures/fonts/audio/JSON;
> pre-T046 — audio is now synthesized, see Assets above),
> touch drag into gameplay, hero-unlock checkpoint, kill+relaunch
> persistence, corrupt-save preservation, back-button and pause/resume.
> arm64-v8a shares the same code/assets and is packaging/ELF-verified;
> no arm64 device was available for a runtime pass.
>
> **T044/T045 (2026-12-10) re-verified on the same Galaxy A10**:
> animation/QA pass on device — home drag-snap + screen fade +
> banner deal-in, board drag with passive-monster hit
> feedback and row scroll, back Game→Home→clean exit, save (56 gold)
> preserved across reinstall (`adb install -r`) and relaunch.
>
> **T040 (2026-12-10) superseded the landscape lock with portrait** and
> re-verified on the same Galaxy A10 (Android 11, <600dp phone): portrait
> lock under forced rotation, tap-select/tap-drop and drag flows, hero at
> column 0 with inventory strip, Thief/Monster-Eye fog case, mid-game
> sleep/wake resume, back policy (Game→Home→clean exit), and save
> persistence across relaunch; 0 asset-load failures in logcat. Arm64
> remains packaging/ELF-verified only (no device). Android 16 behaviors
> (game-exemption on ≥600dp screens, predictive back — mitigated by the
> interim `enableOnBackInvokedCallback=false`, edge-to-edge) are
> **not** device-verified; split-screen resize is a pinned-raylib
> limitation (best-effort, waived in T040).

## Debug vs production

This task produces **debug-signed** artifacts only (local
`~/.android/debug.keystore`, conventional `android` passwords, `chmod 600`,
never committed). Production would additionally require: an external release
keystore with secure backup, monotonic `versionCode`, `debuggable=false`
(the checked-in manifest default), ProGuard/R8 + lint decisions, Play
target-SDK policy re-verification, and — blocking — asset redistribution
rights: `assets/fonts/Zepto-Regular.ttf` embeds "Do not redistribute or
modify" (© 2009 Domenico Mazza), so it must be replaced or permission
obtained before sharing any build; PearSoda and other file assets are
likewise unverified (see `NOTICE`). Audio needs no clearance: it is
first-party synthesized code (T046). None of the file-asset caveats are
claimed resolved here.

## Rollback

For a T040-only rollback (portrait → landscape): pre-T040 debug APKs are
preserved outside `dist/` (which `make clean` wipes) at
`~/cardgame-rollback-pre-t040/` — arm64-v8a SHA-256
`a0e8675f1ba8513c1fbbc79800be237c76bb7e49c8e467d65b0c94840a58677d`,
armeabi-v7a SHA-256
`64959c82b12b7e1cb05b588eea6a6f925ac30c44b8734cb4f377252ea713c443`.
Same signature + `versionCode=1` → `adb install -r` downgrades in place;
save format is unchanged, so either APK reads the same `save.json`.
Source rollback is `git revert` of the T040 range (shared constants revert
both platforms at once).

The pre-migration Makefile + `vendor/raylib` are superseded by CMake +
pinned FetchContent (hashes in `CMakeLists.txt`). Savedata files are
format-compatible (`saveAccount` schema unchanged); keep a copy of any
known-good `save.json` outside the repo before migrating builds.

Rollback means reverting the whole T036 diff, **or** restoring the old
Makefile *with* the two new sources it now needs (`src/core/paths.cpp`,
`src/core/persistence.cpp` — current screens/main reference them) and
re-provisioning vendored raylib 6.0:

```bash
git checkout <pre-T036-commit> -- Makefile   # legacy rules (vendor-based)
# add src/core/paths.cpp + src/core/persistence.cpp to SRC in that Makefile
mkdir -p vendor/raylib
curl -fsSL -o /tmp/raylib-6.0.tar.gz https://github.com/raysan5/raylib/archive/refs/tags/6.0.tar.gz
# must hash to 2b3ee1e2120c7a0796b33062c7e9a694dd8a8caa56a96319ac8c8ecf54a90d0b
sha256sum /tmp/raylib-6.0.tar.gz
tar -xzf /tmp/raylib-6.0.tar.gz -C /tmp
make -C /tmp/raylib-6.0/src PLATFORM=PLATFORM_DESKTOP   # produces libraylib.a (needs X11/GLFW dev headers)
cp /tmp/raylib-6.0/src/*.h /tmp/raylib-6.0/src/libraylib.a vendor/raylib/
make clean && make && make test
```
