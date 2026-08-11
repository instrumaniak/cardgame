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
  bool isAltDown = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);

  if (IsKeyPressed(KEY_F11) || (isAltDown && IsKeyPressed(KEY_ENTER))) {
    ToggleFullscreen();
  }
}

} // namespace game
