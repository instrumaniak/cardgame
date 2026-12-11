cmake_minimum_required(VERSION 3.25...3.30)
if(CMAKE_BINARY_DIR STREQUAL CMAKE_SOURCE_DIR)
  message(FATAL_ERROR "In-source builds are not supported; use a separate build directory (e.g. cmake -S . -B build).")
endif()
project(cardgame VERSION 1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

include(FetchContent)

# Formatting targets are defined before FetchContent so `make format-check`
# works on a clean/offline checkout without downloading dependencies.
# Formatting is optional for building: only define real targets when
# clang-format is available, otherwise fail loudly at use time.
if(NOT ANDROID)
  find_program(CLANG_FORMAT_EXECUTABLE NAMES clang-format)
  file(
    GLOB_RECURSE FORMAT_SOURCES
    CONFIGURE_DEPENDS
    ${PROJECT_SOURCE_DIR}/src/*.cpp
    ${PROJECT_SOURCE_DIR}/src/*.h
  )
  if(CLANG_FORMAT_EXECUTABLE)
    add_custom_target(format COMMAND ${CLANG_FORMAT_EXECUTABLE} -i ${FORMAT_SOURCES})
    add_custom_target(
      format-check
      COMMAND ${CLANG_FORMAT_EXECUTABLE} --dry-run --Werror ${FORMAT_SOURCES}
    )
  else()
    message(WARNING "clang-format not found; format/format-check targets will error")
    add_custom_target(
      format
      COMMAND ${CMAKE_COMMAND} -E echo "error: clang-format not found; install clang-format to use this target" >&2
      COMMAND ${CMAKE_COMMAND} -E false
    )
    add_custom_target(
      format-check
      COMMAND ${CMAKE_COMMAND} -E echo "error: clang-format not found; install clang-format to use this target" >&2
      COMMAND ${CMAKE_COMMAND} -E false
    )
  endif()
endif()

# --- Cardgame Lab options (T039) ---------------------------------------------
# Development-only tooling. OFF by default; enabling on Android is a fatal
# configuration error so ImGui/Tracy-style linked libraries can never enter
# the shipped Android `main` target, even behind call-site guards.
option(CARDGAME_DEBUG_TOOLS "Build Cardgame Lab debug tools (desktop only)" OFF)
option(CARDGAME_TRACY "Link pinned Tracy 0.15.0 client (requires CARDGAME_DEBUG_TOOLS)" OFF)
if(CARDGAME_DEBUG_TOOLS AND ANDROID)
  message(FATAL_ERROR "CARDGAME_DEBUG_TOOLS is desktop-only and must be OFF for Android builds")
endif()
if(CARDGAME_TRACY AND NOT CARDGAME_DEBUG_TOOLS)
  message(FATAL_ERROR "CARDGAME_TRACY requires CARDGAME_DEBUG_TOOLS=ON")
endif()
if(CARDGAME_TRACY AND EMSCRIPTEN)
  message(FATAL_ERROR "CARDGAME_TRACY is not supported for Emscripten builds")
endif()
if(CARDGAME_TRACY AND CMAKE_CXX_FLAGS MATCHES "fsanitize")
  message(FATAL_ERROR "Tracy must never be combined with sanitizer flags (T039 slice f)")
endif()

# Deterministic SFX synthesis (T046): forbid FP contraction in the one
# TU whose byte-identical-across-hosts output is a tested property; an
# FMA contraction in its interpolation/filter math can differ by 1 LSB
# across targets (measured in review). Applies to every target that
# compiles the file (cardgame, Android main, run_tests, balance_sim).
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  set_source_files_properties(
    src/logic/sfx_synth.cpp
    PROPERTIES COMPILE_OPTIONS "-ffp-contract=off"
  )
endif()

# Currently checked production inventory (29 Makefile sources) + paths/persistence.
set(GAME_SOURCES
  src/main.cpp
  src/core/resource.cpp
  src/core/layout.cpp
  src/core/screen.cpp
  src/core/typography.cpp
  src/core/components.cpp
  src/core/paths.cpp
  src/core/persistence.cpp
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
  src/logic/sfx_synth.cpp
  src/data/game_data.cpp
  src/anim/anim.cpp
)

set(RAYLIB_VERSION 6.0)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(WITH_PIC ON CACHE BOOL "" FORCE)
if(ANDROID)
  set(PLATFORM Android CACHE STRING "" FORCE)
elseif(NOT DEFINED PLATFORM OR PLATFORM STREQUAL "")
  set(PLATFORM Desktop CACHE STRING "" FORCE)
endif()

# Android always uses the hash-pinned tarball: a host system raylib config
# must never be picked up accidentally for a cross build. Desktop may use a
# system raylib 6.0 via FIND_PACKAGE_ARGS.
if(ANDROID)
  FetchContent_Declare(
    raylib
    DOWNLOAD_EXTRACT_TIMESTAMP OFF
    URL https://github.com/raysan5/raylib/archive/refs/tags/${RAYLIB_VERSION}.tar.gz
    URL_HASH SHA256=2b3ee1e2120c7a0796b33062c7e9a694dd8a8caa56a96319ac8c8ecf54a90d0b
  )
else()
  FetchContent_Declare(
    raylib
    DOWNLOAD_EXTRACT_TIMESTAMP OFF
    URL https://github.com/raysan5/raylib/archive/refs/tags/${RAYLIB_VERSION}.tar.gz
    URL_HASH SHA256=2b3ee1e2120c7a0796b33062c7e9a694dd8a8caa56a96319ac8c8ecf54a90d0b
    FIND_PACKAGE_ARGS ${RAYLIB_VERSION}
  )
endif()
FetchContent_MakeAvailable(raylib)

find_package(nlohmann_json 3.11.3 EXACT QUIET)
if(NOT nlohmann_json_FOUND)
  set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
  set(JSON_Install OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(
    json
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
  set_target_properties(
    main
    PROPERTIES
      OUTPUT_NAME main
      PREFIX lib
      SUFFIX .so
      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/${ANDROID_ABI}"
  )
  # paths.cpp reads ANativeActivity::internalDataPath via raylib's GetAndroidApp().
  target_include_directories(
    main PRIVATE ${CMAKE_ANDROID_NDK}/sources/android/native_app_glue
  )
else()
  set(GAME_TARGET cardgame)
  add_executable(cardgame ${GAME_SOURCES})
  # Desktop comparison captures (tools/compare) use GAME_TEST_* env hooks.
  # They are compiled out on Android (see PLATFORM_ANDROID guards).
  target_compile_definitions(cardgame PRIVATE CARDGAME_TEST_HOOKS)
endif()

target_include_directories(${GAME_TARGET} PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(${GAME_TARGET} PRIVATE raylib nlohmann_json::nlohmann_json)

# --- Cardgame Lab sources (desktop tools builds only) -------------------------
if(CARDGAME_DEBUG_TOOLS AND NOT ANDROID AND NOT EMSCRIPTEN)
  target_compile_definitions(${GAME_TARGET} PRIVATE CARDGAME_DEBUG_TOOLS)
  target_sources(
    ${GAME_TARGET}
    PRIVATE
      src/debug/trace_writer.cpp
      src/debug/hot_reload.cpp
      src/debug/sfx_dump.cpp
      src/debug/debug_overlay.cpp
      src/render/debug_draw.cpp
      src/logic/trace.cpp
      src/logic/scenario.cpp
  )
  if(CARDGAME_TRACY)
    set(TRACY_ENABLE ON CACHE BOOL "" FORCE) # Tracy's CMake defaults this OFF
    set(TRACY_ON_DEMAND ON CACHE BOOL "" FORCE)
    set(TRACY_ONLY_LOCALHOST ON CACHE BOOL "" FORCE)
    FetchContent_Declare(
      tracy
      URL https://github.com/wolfpld/tracy/archive/refs/tags/v0.15.0.tar.gz
      URL_HASH SHA256=3d57da54aa67d7875da1e8fecd0bd5957675cef73c27dd52bffb6ab8d290a5e6
      DOWNLOAD_EXTRACT_TIMESTAMP OFF
    )
    FetchContent_MakeAvailable(tracy)
    target_compile_definitions(${GAME_TARGET} PRIVATE CARDGAME_TRACY)
    target_link_libraries(${GAME_TARGET} PRIVATE Tracy::TracyClient)
  endif()
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(${GAME_TARGET} PRIVATE -Wall -Wextra)
endif()

if(ANDROID)
  # raylib additionally propagates its own Android link options (fopen wrap,
  # ANativeActivity_onCreate) via INTERFACE_LINK_OPTIONS.
  target_link_libraries(main PRIVATE android log)
  target_link_options(main PRIVATE "LINKER:-u,ANativeActivity_onCreate")
  if(ANDROID_ABI STREQUAL "arm64-v8a")
    # 16 KiB page-size devices require 16 KiB-aligned ELF segments.
    target_link_options(main PRIVATE "LINKER:-z,max-page-size=16384")
  endif()
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_libraries(cardgame PRIVATE m pthread dl rt)
elseif(APPLE)
  target_link_libraries(
    cardgame PRIVATE "-framework IOKit" "-framework Cocoa" "-framework OpenGL"
  )
endif()

# --- Tests -------------------------------------------------------------------
option(CARDGAME_BUILD_TESTS "Build tests" ON)

# Pure logic + data sources shared by run_tests and the headless balance sim.
# No raylib library is linked: types.h includes raylib.h header-only.
set(LOGIC_AND_DATA_SOURCES
  src/anim/anim.cpp
  src/core/paths.cpp
  src/data/game_data.cpp
  src/logic/account.cpp
  src/logic/board_gen.cpp
  src/logic/card_effects.cpp
  src/logic/combat.cpp
  src/logic/items.cpp
  src/logic/level_config.cpp
  src/logic/scenario.cpp
  src/logic/sfx_synth.cpp
  src/logic/trace.cpp
  src/logic/turn_flow.cpp
)

if(CARDGAME_BUILD_TESTS AND NOT ANDROID)
  find_package(doctest 2.4.8 EXACT CONFIG QUIET)
  if(NOT doctest_FOUND)
    FetchContent_Declare(
      doctest
      URL https://github.com/doctest/doctest/archive/refs/tags/v2.4.8.tar.gz
      URL_HASH SHA256=f52763630aa17bd9772b54e14b6cdd632c87adf0169455a86a49bd94abf2cd83
      DOWNLOAD_EXTRACT_TIMESTAMP OFF
    )
    FetchContent_MakeAvailable(doctest)
  endif()

  add_executable(
    run_tests
    src/test_main.cpp
    ${LOGIC_AND_DATA_SOURCES}
    src/tools/sim_core.cpp
    src/data/test_game_data.cpp
    src/logic/test_account.cpp
    src/logic/test_board_gen.cpp
    src/logic/test_card_effects.cpp
    src/logic/test_combat.cpp
    src/logic/test_easing.cpp
    src/logic/test_fog.cpp
    src/logic/test_input.cpp
    src/logic/test_integration.cpp
    src/logic/test_items.cpp
    src/logic/test_level_config.cpp
    src/logic/test_sfx_synth.cpp
    src/logic/test_turn_flow.cpp
    src/logic/test_rng_trace_scenario.cpp
    src/logic/test_sim_core.cpp
  )

  # src/test_main.cpp provides DOCTEST_CONFIG_IMPLEMENT + custom main.
  target_include_directories(run_tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
  target_link_libraries(run_tests PRIVATE doctest::doctest nlohmann_json::nlohmann_json)

  # types.h includes raylib.h: include dirs only, never link libraylib here.
  if(DEFINED RAYLIB_INCLUDE_DIRS AND RAYLIB_INCLUDE_DIRS)
    target_include_directories(run_tests PRIVATE ${RAYLIB_INCLUDE_DIRS})
  elseif(TARGET raylib AND DEFINED raylib_SOURCE_DIR AND raylib_SOURCE_DIR)
    target_include_directories(run_tests PRIVATE ${raylib_SOURCE_DIR}/src)
  elseif(TARGET raylib)
    target_include_directories(
      run_tests PRIVATE $<TARGET_PROPERTY:raylib,INTERFACE_INCLUDE_DIRECTORIES>
    )
  endif()

  include(CTest)
  add_test(NAME run_tests COMMAND run_tests WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
endif()

# --- Headless balance simulator (T039 slice h, tools builds only) -------------
if(CARDGAME_DEBUG_TOOLS AND NOT ANDROID AND NOT EMSCRIPTEN)
  add_executable(balance_sim src/tools/balance_sim.cpp src/tools/sim_core.cpp ${LOGIC_AND_DATA_SOURCES})
  target_include_directories(balance_sim PRIVATE ${PROJECT_SOURCE_DIR}/src)
  target_link_libraries(balance_sim PRIVATE nlohmann_json::nlohmann_json)
  if(DEFINED RAYLIB_INCLUDE_DIRS AND RAYLIB_INCLUDE_DIRS)
    target_include_directories(balance_sim PRIVATE ${RAYLIB_INCLUDE_DIRS})
  elseif(TARGET raylib AND DEFINED raylib_SOURCE_DIR AND raylib_SOURCE_DIR)
    target_include_directories(balance_sim PRIVATE ${raylib_SOURCE_DIR}/src)
  elseif(TARGET raylib)
    target_include_directories(
      balance_sim PRIVATE $<TARGET_PROPERTY:raylib,INTERFACE_INCLUDE_DIRECTORIES>
    )
  endif()
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(balance_sim PRIVATE -Wall -Wextra)
  endif()
endif()

# --- Offline validation gates (T039 slice b) ----------------------------------
if(NOT ANDROID)
  find_program(PYTHON3_EXECUTABLE NAMES python3 python)
  if(PYTHON3_EXECUTABLE)
    add_custom_target(
      check-data
      COMMAND ${PYTHON3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/lab/check_data.py
              --source-dir ${PROJECT_SOURCE_DIR}
      WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
      COMMENT "Validating game JSON data (schemas + semantic checks)"
    )
    add_custom_target(
      check-assets
      COMMAND ${PYTHON3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/lab/check_assets.py
              --source-dir ${PROJECT_SOURCE_DIR}
      WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
      COMMENT "Validating shipped assets (manifest, sprite bounds, licences)"
    )
  else()
    message(WARNING "python3 not found; check-data/check-assets targets unavailable")
  endif()
endif()

# --- Desktop asset staging ---------------------------------------------------
if(NOT ANDROID AND NOT EMSCRIPTEN)
  if(EXISTS ${PROJECT_SOURCE_DIR}/assets)
    add_custom_command(
      TARGET cardgame
      POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E rm -rf $<TARGET_FILE_DIR:cardgame>/assets
      COMMAND
        ${CMAKE_COMMAND} -E copy_directory ${PROJECT_SOURCE_DIR}/assets
        $<TARGET_FILE_DIR:cardgame>/assets
      COMMENT "Staging assets next to cardgame"
    )
  else()
    message(WARNING "assets/ not found; desktop binary will miss shipped assets")
  endif()
endif()

# --- Preserved workflows -----------------------------------------------------
if(NOT ANDROID)
  add_custom_target(
    run
    COMMAND $<TARGET_FILE:cardgame>
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    DEPENDS cardgame
  )
endif()
