// src/render/board_draw.h — Board grid drawing with fog behavior
#pragma once

#include "core/entities.h"
#include "core/resource.h"

#include <vector>

namespace game::render {

void drawBoard(
  const ResourceManager& res,
  const std::vector<std::vector<CardSlot>>& board,
  int currentRow,
  float x,
  float y,
  const std::vector<Card>& items,
  int hoveredCol = -1,
  bool hoverValid = false,
  bool revealHidden = false,   // T039 debug tools only; shipping passes false
  float rowOffsetY = 0.0f,     // T044 row-scroll offset (0 at rest)
  float dealTime = -1.0f,      // T044 seconds since board dealt; <0 = no deal-in
  float scrollProgress = -1.0f // T045 0..1 during row scroll; <0 = not scrolling
);

} // namespace game::render
