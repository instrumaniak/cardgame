// src/render/hero_draw.h — Hero card drawing (shared by home + game screens)
#pragma once

#include "core/resource.h"
#include "core/types.h"
#include "raylib.h"

namespace game::render {

// Full hero card front (T041): cream bg, clipped web-transform illustration,
// hero frame, and the HP heart + red current / grey max + shield readout.
// `cardRect` is the destination card bounds; metrics scale from the web
// 128x168 hero card. Used by the home grid, drop slot, drag ghost, and the
// on-board hero so every surface renders the identical card.
void drawHeroCardFront(
  const ResourceManager& res,
  const Hero& hero,
  Rectangle cardRect,
  int healthCurrent,
  int healthMax,
  int shield,
  float opacity = 1.0f
);

void drawHeroOnBoard(
  const ResourceManager& res,
  const Hero& hero,
  float x,
  float y,
  float scale,
  bool isReady,
  bool isDragging,
  int healthCurrent,
  int healthMax,
  int shield
);

} // namespace game::render
