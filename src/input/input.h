#pragma once

#include "core/layout.h"
#include "raylib.h"

namespace game {

struct DragState {
  bool active = false;
  Vector2 offset = {0, 0};
  Vector2 position = {0, 0};
  int hoveredCol = -1;
  bool hoverValid = false;
  int sourceIndex = -1;
};

Vector2 virtualMousePosition(const Layout& layout);
DragState& getDragState();
void handleGlobalInput();

} // namespace game
