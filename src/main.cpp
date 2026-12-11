// src/main.cpp — application entry point

#include "core/constants.h"
#include "core/layout.h"
#include "core/paths.h"
#include "core/resource.h"
#include "core/screen.h"
#include "debug/profile_zones.h"
#include "input/input.h"
#include "raylib.h"

#ifdef CARDGAME_DEBUG_TOOLS
#include "debug/debug_overlay.h"
#include "debug/sfx_dump.h"
#include "logic/scenario.h"
#include "screens/game_screen.h"

#include <filesystem>
#include <fstream>
#endif

#ifdef PLATFORM_ANDROID
#include <android_native_app_glue.h>

extern "C" android_app* GetAndroidApp(void); // verified pinned raylib 6.0
#endif

int main(int /*argc*/, char* /*argv*/[]) {
#ifdef PLATFORM_ANDROID
  // kAppName::data() points at a string literal with static lifetime.
  InitWindow(game::DESIGN_WIDTH, game::DESIGN_HEIGHT, game::kAppName.data());
  // SetExitKey MUST come after InitWindow: rcore resets exitKey to KEY_ESCAPE
  // during InitWindow. Android back is also consumed by pinned raylib itself.
  SetExitKey(KEY_NULL); // keyboard ESC must not exit mid-game
#else
  SetConfigFlags(FLAG_WINDOW_RESIZABLE);
  InitWindow(game::INITIAL_WINDOW_WIDTH, game::INITIAL_WINDOW_HEIGHT, game::kAppName.data());
#endif
  if (!IsWindowReady()) {
    return 1;
  }

#ifndef PLATFORM_ANDROID
  // Keep the first portrait window fully reachable on short/scaled displays:
  // if the desired size exceeds the monitor, shrink proportionally (leaving a
  // top+bottom reserve for decorations/taskbar) and recenter. Runs only
  // after IsWindowReady so a failed InitWindow never reaches monitor APIs on
  // a null handle. Pinned raylib 6.0 has no workarea query, so this uses the
  // monitor video mode minus the reserve. (Wayland may ignore the reposition;
  // the resize still applies.)
  {
    constexpr int WINDOW_RESERVE_WIDTH = 16;
    constexpr int WINDOW_RESERVE_HEIGHT = 96; // 48 top + 48 bottom
    constexpr int WINDOW_MIN_WIDTH = 54;
    constexpr int WINDOW_MIN_HEIGHT = 96;
    int monitor = GetCurrentMonitor();
    int monitorWidth = GetMonitorWidth(monitor);
    int monitorHeight = GetMonitorHeight(monitor);
    if (
      monitorWidth > 0 && monitorHeight > 0 &&
      (monitorWidth < game::INITIAL_WINDOW_WIDTH || monitorHeight < game::INITIAL_WINDOW_HEIGHT)
    ) {
      float availW = static_cast<float>(monitorWidth - WINDOW_RESERVE_WIDTH);
      float availH = static_cast<float>(monitorHeight - WINDOW_RESERVE_HEIGHT);
      float scaleX = availW / static_cast<float>(game::INITIAL_WINDOW_WIDTH);
      float scaleY = availH / static_cast<float>(game::INITIAL_WINDOW_HEIGHT);
      float scale = scaleX < scaleY ? scaleX : scaleY;
      if (scale > 0.0f && scale < 1.0f) {
        int windowW = static_cast<int>(game::INITIAL_WINDOW_WIDTH * scale);
        int windowH = static_cast<int>(game::INITIAL_WINDOW_HEIGHT * scale);
        if (windowW >= WINDOW_MIN_WIDTH && windowH >= WINDOW_MIN_HEIGHT) {
          SetWindowSize(windowW, windowH);
          // GLFW centered the original (oversized) window before the resize;
          // recenter the shrunken window on the monitor so its top is on-screen.
          Vector2 monitorPos = GetMonitorPosition(monitor);
          SetWindowPosition(
            static_cast<int>(monitorPos.x + (monitorWidth - windowW) / 2),
            static_cast<int>(monitorPos.y + (monitorHeight - windowH) / 2)
          );
        }
      }
    }
  }
#endif

  InitAudioDevice();
  SetTargetFPS(game::TARGET_FPS);

  game::ResourceManager res;
  res.loadAll();

#ifdef CARDGAME_DEBUG_TOOLS
  // Ear-tuning dump (T046): re-runs the deterministic synth and writes
  // WAVs when GAME_TEST_SFX_DUMP_DIR is set. Desktop lab builds only.
  game::debug::dumpSynthWavsFromEnv();
#endif

  game::Layout layout;
  layout.init();

  game::ScreenManager screens;
  screens.init(res, layout);
  screens.switchTo(game::ScreenID::Home);

#ifdef CARDGAME_DEBUG_TOOLS
  // Cardgame Lab (desktop development builds only; never linked on Android).
  game::debug::DebugOverlay lab;
  {
    // Watched paths resolve through assetPath() — the same mapping the
    // loaders use — not literal CWD-relative strings. Directory contents
    // are snapshotted once at startup: files created later need a restart
    // (documented in docs/cardgame-lab.md).
    std::vector<std::string> watched;
    const char* dataFiles[] = {
      "assets/data/cards.json",
      "assets/data/items.json",
      "assets/data/heroes.json",
      "assets/data/levels.json",
      "assets/data/biomes.json",
    };
    for (const char* f : dataFiles) {
      watched.push_back(game::assetPath(f));
    }
    std::error_code ec;
    for (const char* dir : {"assets/img", "assets/fonts"}) {
      std::string resolvedDir = game::assetPath(dir);
      for (const auto& entry : std::filesystem::directory_iterator(resolvedDir, ec)) {
        if (!entry.is_regular_file(ec)) {
          continue;
        }
        std::string path = entry.path().string();
        auto hasExt = [&path](const char* ext) {
          size_t n = std::string(ext).size();
          return path.size() >= n && path.compare(path.size() - n, n, ext) == 0;
        };
        if (hasExt(".png") || hasExt(".ttf")) {
          watched.push_back(path);
        }
      }
    }
    lab.initWatcher(watched);
    lab.lastMessage = "lab ready (F3)";
  }
  auto* labGame = static_cast<game::GameScreen*>(screens.getScreen(game::ScreenID::Game));
#endif

  while (!WindowShouldClose()) {
    CARDGAME_ZONE("frame");
#ifdef CARDGAME_DEBUG_TOOLS
    lab.handleKeys();
#endif
    float dt = GetFrameTime();
    if (dt > 0.05f) {
      dt = 0.05f;
    } else if (dt < 0.0f) {
      dt = 0.0f;
    }
    int windowWidth = GetScreenWidth();
    int windowHeight = GetScreenHeight();

    game::handleGlobalInput();

#ifdef PLATFORM_ANDROID
    // Android back policy (pinned raylib consumes back/menu at the input
    // callback, so the OS never sees it; we poll KEY_BACK here instead):
    //   Game/Win/Lose -> Home (in-progress run abandoned; checkpointed
    //                     progress on disk is untouched and Home reloads it)
    //   Home          -> clean exit via the normal cleanup path below
    // KEY_ESCAPE (physical keyboard) is treated identically.
    if (IsKeyPressed(KEY_BACK) || IsKeyPressed(KEY_ESCAPE)) {
      if (screens.currentId() == game::ScreenID::Home) {
        break;
      }
      screens.switchTo(game::ScreenID::Home);
    }
#endif

#ifdef PLATFORM_ANDROID
    // GetScreenWidth() never reaches 0 on Android (InitWindow size is kept
    // across APP_CMD_TERM_WINDOW), so detect the destroyed EGL surface via
    // the glue: android_app->window is NULL while no surface exists.
    {
      const android_app* app = GetAndroidApp();
      if (app == nullptr || app->window == nullptr) {
        PollInputEvents();
        continue;
      }
    }
#endif
    if (windowWidth <= 0 || windowHeight <= 0) {
      // No surface to render to. Poll so lifecycle/resize/surface events are
      // processed (EndDrawing would normally do this), but do not update
      // gameplay or touch the render texture while the surface is gone.
      PollInputEvents();
      continue;
    }

    layout.compute(windowWidth, windowHeight);

#ifdef CARDGAME_DEBUG_TOOLS
    // Frame-boundary lab actions, before gameplay update (never mid-draw).
    {
      bool captured = lab.wantsCaptureMouse(layout);
      for (auto sid : {
             game::ScreenID::Home, game::ScreenID::Game, game::ScreenID::Win, game::ScreenID::Lose
           }) {
        if (game::Screen* scr = screens.getScreen(sid)) {
          scr->setInputCapturedByLab(captured);
        }
      }
      if (labGame) {
        labGame->setRevealHidden(lab.revealHidden);
        labGame->setDebugInputCaptured(captured);
        if (captured && labGame->debugAnimationInfo().dragging) {
          labGame->debugResetTransientState(); // cancel an in-flight drag
        }
      }
      std::vector<std::string> changed = lab.pollReloads(GetTime());
      bool dataChanged = false;
      int assetFailures = 0;
      for (const auto& path : changed) {
        if (path.size() >= 5 && path.compare(path.size() - 5, 5, ".json") == 0) {
          dataChanged = true; // coalesced into one whole-set reload below
        } else if (!res.reloadByPath(path)) {
          ++assetFailures;
        }
      }
      if (dataChanged) {
        bool ok = labGame && labGame->debugReloadData();
        lab.lastMessage =
          ok ? "reloaded data (re-enriched)" : "data reload failed (last good kept)";
      }
      if (assetFailures > 0) {
        lab.lastMessage =
          "asset reload failures: " + std::to_string(assetFailures) + " (last good kept)";
      }
      if (lab.reloadRequested) {
        lab.reloadRequested = false;
        bool ok = labGame && labGame->debugReloadData();
        int failures = 0;
        for (const auto& key : res.textureKeys()) {
          if (!res.reloadTexture(key)) {
            ++failures;
          }
        }
        for (const auto& key : res.soundKeys()) {
          if (!res.reloadSound(key)) {
            ++failures;
          }
        }
        for (const auto& key : res.fontKeys()) {
          if (!res.reloadFont(key)) {
            ++failures;
          }
        }
        lab.lastMessage =
          ok ? ("manual reload ok (re-enriched), asset failures: " + std::to_string(failures))
             : "data reload failed (last good kept)";
      }
      if (lab.dumpRequested) {
        lab.dumpRequested = false;
        if (labGame) {
          std::error_code ec;
          std::filesystem::create_directories("build/debug", ec);
          std::ofstream out("build/debug/state.json");
          if (!ec && out.is_open()) {
            out << game::logic::scenarioToJson(labGame->debugExportScenario());
            lab.lastMessage = "dumped build/debug/state.json";
          } else {
            lab.lastMessage = "dump failed";
          }
        }
      }
      if (lab.regenerateRequested) {
        lab.regenerateRequested = false;
        if (labGame && screens.currentId() == game::ScreenID::Game) {
          labGame->debugRegenerate(42);
          lab.lastMessage = "regenerated seed 42";
        } else {
          lab.lastMessage = "regenerate needs Game screen";
        }
      }
    }
#endif

#ifdef CARDGAME_DEBUG_TOOLS
    double labBusyStart = GetTime();
#endif
    {
      CARDGAME_ZONE("update");
      screens.update(dt);
    }

    BeginTextureMode(layout.renderTexture);
    ClearBackground(BLACK);
    {
      CARDGAME_ZONE("draw");
      screens.draw();
    }
#ifdef CARDGAME_DEBUG_TOOLS
    lab.draw(screens, screens.currentId() == game::ScreenID::Game ? labGame : nullptr, res, layout);
#endif
    EndTextureMode();

#ifdef CARDGAME_DEBUG_TOOLS
    lab.recordBusy(static_cast<float>((GetTime() - labBusyStart) * 1000.0));
    lab.processScreenshot(layout, screens.currentId());
#endif
    CARDGAME_FRAME_MARK();

    BeginDrawing();
    // Blend letterbox bars into the current screen's background (T040).
    ClearBackground(screens.currentBackgroundColor());
    DrawTexturePro(
      layout.renderTexture.texture,
      {
        0.0f,
        0.0f,
        static_cast<float>(layout.renderTexture.texture.width),
        -static_cast<float>(layout.renderTexture.texture.height),
      },
      layout.dstRect,
      {0.0f, 0.0f},
      0.0f,
      WHITE
    );
    EndDrawing();
  }

  res.unloadAll();
  UnloadRenderTexture(layout.renderTexture);
  CloseAudioDevice();
  CloseWindow();
  return 0;
}
