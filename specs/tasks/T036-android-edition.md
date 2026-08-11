# T036: Android edition

## Goal

Port the game to Android by migrating from Makefile to CMake with FetchContent
for raylib dependency management, then cross-compile for arm64-v8a and
armeabi-v7a and package as an APK.

## Depends On

(None — standalone porting task)

## Phase:

7

## Critical:

false

## Spec References

- `specs/raylib-cpp/00-project-setup.md`
- `specs/raylib-cpp/04-build-test.md`
- raylib Android wiki: https://github.com/raysan5/raylib/wiki/Working-for-Android-(on-Linux)
- raylib-game-template CMakeLists.txt (official reference)

## Files to Create/Modify

### Create
- `CMakeLists.txt` — Build system replacing Makefile
- `scripts/build-android-apk.sh` — APK packaging shell script (~80 lines)
- `android/NativeLoader.java` — 6-line Java loader extending NativeActivity
- `android/AndroidManifest.xml` — App manifest (landscape, fullscreen, GLES 2.0)

### Modify
- `src/main.cpp` — Add `#ifdef PLATFORM_ANDROID` guards (ESC key, fullscreen)
- `src/data/game_data.cpp` — Replace `std::ifstream` with `LoadFileText()` in `readFile()`
- `src/screens/home_screen.cpp` — Replace `std::ifstream`/`std::ofstream` with raylib file API
- `src/screens/game_screen.cpp` — Replace `std::ifstream` with `LoadFileText()`
- `src/screens/win_screen.cpp` — Replace `std::ofstream` with `SaveFileText()`
- `src/screens/lose_screen.cpp` — Replace `std::ofstream` with `SaveFileText()`
- `.gitignore` — Remove `vendor/` line, add `build*/` patterns

### Delete
- `Makefile` — Replaced by CMakeLists.txt
- `vendor/raylib/*` — No longer needed (FetchContent handles it)

## Implementation Steps

### Step 1: Create CMakeLists.txt

Replace the Makefile with a CMake build system using FetchContent for raylib.
Key decisions:
- Use `FIND_PACKAGE_ARGS` (CMake 3.24+) so system-installed raylib is tried first
- Keep nlohmann/json as system dependency with FetchContent fallback
- Define separate `run_tests` target for doctest (logic-only, no raylib)
- Handle platform-specific link flags (`-lm -lpthread -ldl -lrt` on Linux,
  `-landroid -llog` on Android, framework linking on macOS)
- Copy assets to build directory post-build for desktop builds

```cmake
cmake_minimum_required(VERSION 3.24...3.30)
project(cardgame LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)

# ── raylib ──────────────────────────────────────────────
set(RAYLIB_VERSION 5.5)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    raylib
    DOWNLOAD_EXTRACT_TIMESTAMP OFF
    URL https://github.com/raysan5/raylib/archive/refs/tags/${RAYLIB_VERSION}.tar.gz
    FIND_PACKAGE_ARGS
)
FetchContent_MakeAvailable(raylib)

# ── nlohmann/json ───────────────────────────────────────
find_package(nlohmann_json 3.11 QUIET)
if(NOT nlohmann_json_FOUND)
    set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
    set(JSON_Install OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    )
    FetchContent_MakeAvailable(json)
endif()

# ── Game executable ─────────────────────────────────────
file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS "src/*.cpp")
list(FILTER GAME_SOURCES EXCLUDE REGEX "test_.*\\.cpp$")
list(FILTER GAME_SOURCES EXCLUDE REGEX "test_main\\.cpp$")

add_executable(${PROJECT_NAME} ${GAME_SOURCES})
target_include_directories(${PROJECT_NAME} PRIVATE src/)
target_link_libraries(${PROJECT_NAME} PRIVATE raylib nlohmann_json::nlohmann_json)

# ── Platform config ─────────────────────────────────────
if(UNIX AND NOT APPLE)
    target_link_libraries(${PROJECT_NAME} PRIVATE m pthread dl rt)
endif()
if(APPLE)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        "-framework IOKit" "-framework Cocoa" "-framework OpenGL")
endif()
if("${PLATFORM}" STREQUAL "Android")
    target_link_libraries(${PROJECT_NAME} PRIVATE android log)
endif()

# ── Tests ───────────────────────────────────────────────
find_package(doctest QUIET)
add_executable(run_tests
    src/test_main.cpp
    ${CMAKE_SOURCE_DIR}/src/logic/*.cpp
    ${CMAKE_SOURCE_DIR}/src/data/*.cpp
    ${CMAKE_SOURCE_DIR}/src/anim/*.cpp
)
target_include_directories(run_tests PRIVATE src/)
target_compile_definitions(run_tests PRIVATE DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN)
if(doctest_FOUND)
    target_link_libraries(run_tests PRIVATE doctest::doctest)
endif()
target_link_libraries(run_tests PRIVATE nlohmann_json::nlohmann_json)

# ── Asset copy (desktop) ────────────────────────────────
if(NOT "${PLATFORM}" STREQUAL "Web" AND NOT "${PLATFORM}" STREQUAL "Android")
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:${PROJECT_NAME}>/assets
    )
endif()
```

### Step 2: Replace file I/O with raylib API

On Android, `std::ifstream`/`std::ofstream` do not work because Android's
`android_fopen()` is only wired through raylib's API. Using `LoadFileText()`
and `SaveFileText()` works cross-platform.

#### `src/data/game_data.cpp` — readFile()

```cpp
// BEFORE:
std::string readFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) return "";
    std::stringstream ss;
    ss << file.rdbuf();
    return ss.str();
}

// AFTER:
std::string readFile(const std::string& path) {
    char* text = LoadFileText(path.c_str());
    if (!text) return "";
    std::string result(text);
    UnloadFileText(text);
    return result;
}
```

Remove `#include <fstream>` and `#include <sstream>` from this file.
Add `#include "raylib.h"` if not already present.

#### Screen files — save.json read/write

Apply this pattern to all 4 screen files:

```cpp
// BEFORE (read):
std::ifstream file("save.json");
if (file.is_open()) {
    std::stringstream ss;
    ss << file.rdbuf();
    _account = logic::loadAccount(ss.str());
}

// AFTER (read):
if (FileExists("save.json")) {
    char* text = LoadFileText("save.json");
    if (text) {
        _account = logic::loadAccount(std::string(text));
        UnloadFileText(text);
    }
}

// BEFORE (write):
std::ofstream saveFile("save.json");
if (saveFile.is_open()) {
    saveFile << logic::saveAccount(_account);
}

// AFTER (write):
SaveFileText("save.json", logic::saveAccount(_account).c_str());
```

Files to update:
- `src/screens/home_screen.cpp` — lines 48-55 (read), line 181-184 (write)
- `src/screens/game_screen.cpp` — lines 49-56 (read)
- `src/screens/win_screen.cpp` — lines 44-47 (write)
- `src/screens/lose_screen.cpp` — lines 45-48 (write)

Remove `#include <fstream>` and `#include <sstream>` where no longer needed.

### Step 3: Update main.cpp for Android

```cpp
// src/main.cpp — add platform guards after includes

int main() {
#ifdef PLATFORM_ANDROID
    SetExitKey(KEY_NULL);  // Prevent accidental exit via back button
    InitWindow(0, 0, "Drop the Volunteer");  // Fullscreen on Android
#else
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(game::DESIGN_WIDTH, game::DESIGN_HEIGHT, "Drop the Volunteer");
#endif
    if (!IsWindowReady()) {
        return 1;
    }
    // ... rest of function unchanged
}
```

### Step 4: Create Android boilerplate

#### `android/NativeLoader.java`

```java
package com.gamelab.cardgame;
public class NativeLoader extends android.app.NativeActivity {
    static { System.loadLibrary("main"); }
}
```

#### `android/AndroidManifest.xml`

```xml
<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android"
        package="com.gamelab.cardgame"
        android:versionCode="1" android:versionName="1.0">
    <uses-sdk android:minSdkVersion="21" android:targetSdkVersion="34"/>
    <uses-feature android:glEsVersion="0x00020000" android:required="true"/>
    <application android:allowBackup="false" android:label="Drop the Volunteer">
        <activity android:name="com.gamelab.cardgame.NativeLoader"
            android:theme="@android:style/Theme.NoTitleBar.Fullscreen"
            android:configChanges="orientation|keyboardHidden|screenSize"
            android:screenOrientation="landscape"
            android:launchMode="singleTask"
            android:clearTaskOnLaunch="true">
            <meta-data android:name="android.app.lib_name" android:value="main"/>
            <intent-filter>
                <action android:name="android.intent.action.MAIN"/>
                <category android:name="android.intent.category.LAUNCHER"/>
            </intent-filter>
        </activity>
    </application>
</manifest>
```

### Step 5: Create APK packaging script

#### `scripts/build-android-apk.sh`

Shell script that:
1. Runs CMake with Android NDK toolchain to build `libcardgame.so`
2. Creates a minimal Android project structure in `android_build/`
3. Generates `NativeLoader.java` and `AndroidManifest.xml`
4. Compiles Java with `javac`, creates DEX with `d8`
5. Packages APK with `aapt`, adds `.so` file, bundles assets
6. Signs with debug keystore, zipaligns, outputs final APK

Supports `arm64-v8a` (default) and `armeabi-v7a` via argument.

```bash
Usage: ./scripts/build-android-apk.sh [arm64-v8a|armeabi-v7a]
```

### Step 6: Update .gitignore

```
# Remove:
# vendor/

# Add/keep:
build/
build-*/
android_build/
*.apk
```

### Step 7: Delete old Makefile

Remove the desktop `Makefile` — CMakeLists.txt replaces it entirely.

### Step 8: Delete vendor/raylib

Remove `vendor/raylib/` — FetchContent downloads and builds raylib automatically.
The `vendor/` directory can be removed entirely or kept empty.

## Constraints

- raylib must be linked **statically** on Android (dynamic linking causes crashes)
- Minimum Android API level: 21 (covers 99%+ of active devices)
- Touch input is auto-mapped to mouse by raylib — no code changes needed
- `LoadDirectoryFiles()` in `resource.cpp` already works cross-platform — no changes
- `nlohmann/json` kept as system dependency with FetchContent fallback
- APK packaging requires Android SDK build-tools (aapt, d8, apksigner, zipalign)
- Doctest tests compile without raylib — pure logic only

## Acceptance Criteria

- [ ] `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build` builds desktop version
- [ ] `./build/cardgame` runs correctly on Linux desktop
- [ ] `cmake -B build-test && cmake --build build-test --target run_tests && ./build-test/run_tests` passes all tests
- [ ] `./scripts/build-android-apk.sh arm64-v8a` produces a signed APK
- [ ] APK installs on Android device via `adb install`
- [ ] Game runs on Android device with correct rendering and touch input
- [ ] Save/load works on Android (save.json persists between sessions)
- [ ] No regressions in desktop build

## Notes

(fill in during/after implementation)
