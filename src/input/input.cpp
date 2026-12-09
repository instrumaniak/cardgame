#include "input/input.h"

namespace game {

namespace {
DragState s_dragState;
} // anonymous namespace

Vector2 virtualMousePosition(const Layout& layout) {
  return layout.screenToVirtual(GetMousePosition());
}

DragState& getDragState() {
  return s_dragState;
}

void handleGlobalInput() {
#ifndef PLATFORM_ANDROID
  bool isAltDown = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);

  if (IsKeyPressed(KEY_F11) || (isAltDown && IsKeyPressed(KEY_ENTER))) {
    ToggleFullscreen();
  }
#endif
  // Android back policy lives in main.cpp: pinned raylib 6.0 consumes
  // back/menu at the input callback (OS never sees it), SetExitKey(KEY_NULL)
  // stops ESC auto-exit, and the main loop polls KEY_BACK to navigate
  // (Game/Win/Lose -> Home, Home -> exit). Saved progress is only written
  // at explicit checkpoints, so abandoning a run via back loses no saved data.
}

} // namespace game
