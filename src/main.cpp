// src/main.cpp — application entry point

#include "core/constants.h"
#include "core/layout.h"
#include "core/paths.h"
#include "core/resource.h"
#include "core/screen.h"
#include "input/input.h"
#include "raylib.h"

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

  game::Layout layout;
  layout.init();

  game::ScreenManager screens;
  screens.init(res, layout);
  screens.switchTo(game::ScreenID::Home);

  while (!WindowShouldClose()) {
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

    screens.update(dt);

    BeginTextureMode(layout.renderTexture);
    ClearBackground(BLACK);
    screens.draw();
    EndTextureMode();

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
