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
  InitWindow(game::DESIGN_WIDTH, game::DESIGN_HEIGHT, game::kAppName.data());
#endif
  if (!IsWindowReady()) {
    return 1;
  }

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
    ClearBackground(BLACK);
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
