// src/render/map_draw.h — Right-hand map column (level dots and card icons)
#pragma once

#include "core/entities.h"
#include "core/resource.h"

namespace game::render {

void drawMap(
  const ResourceManager& res,
  const std::vector<std::vector<CardSlot>>& board,
  int currentRow,
  float x,
  float y,
  float width,
  float height
);

} // namespace game::render
