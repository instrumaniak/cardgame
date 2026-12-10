#pragma once

#include "core/layout.h"
#include "raylib.h"

namespace game {

// Fraction of `dragged`'s area overlapping `target` (0..1). Mirrors
// interact.js dropzone `overlap` (T044): the web build accepts a drop
// at overlap .3 instead of requiring the dragged card's centre to
// enter the target rect.
inline float rectOverlapRatio(Rectangle dragged, Rectangle target) {
  float draggedArea = dragged.width * dragged.height;
  if (draggedArea <= 0.0f) {
    return 0.0f;
  }
  float overlapX =
    (dragged.x + dragged.width < target.x) || (target.x + target.width < dragged.x)
      ? 0.0f
      : (dragged.x + dragged.width > target.x + target.width ? target.x + target.width
                                                             : dragged.x + dragged.width) -
          (dragged.x > target.x ? dragged.x : target.x);
  float overlapY =
    (dragged.y + dragged.height < target.y) || (target.y + target.height < dragged.y)
      ? 0.0f
      : (dragged.y + dragged.height > target.y + target.height ? target.y + target.height
                                                               : dragged.y + dragged.height) -
          (dragged.y > target.y ? dragged.y : target.y);
  if (overlapX <= 0.0f || overlapY <= 0.0f) {
    return 0.0f;
  }
  float ratio = (overlapX * overlapY) / draggedArea;
  return ratio > 1.0f ? 1.0f : ratio;
}

inline bool rectOverlapsEnough(Rectangle dragged, Rectangle target, float minRatio) {
  return rectOverlapRatio(dragged, target) >= minRatio;
}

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
