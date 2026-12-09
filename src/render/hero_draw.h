// src/render/hero_draw.h — Hero card drawing on the game board
#pragma once

#include "core/resource.h"
#include "core/types.h"

namespace game::render {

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
