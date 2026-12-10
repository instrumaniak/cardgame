// src/render/menu_draw.h — HOME screen menu drawing (title, hero grid, gold)
#pragma once

#include "core/constants.h"
#include "core/resource.h"
#include "core/types.h"

#include <vector>

namespace game::render {

void drawMenuBar(const ResourceManager& res, float screenWidth, int gold);

void drawHomeTitle(const ResourceManager& res, float screenWidth);

void drawDropCard(
  const ResourceManager& res,
  float pulseTime,
  float screenWidth,
  float y,
  const Hero* selectedHero = nullptr,
  bool isDragHover = false
);

void drawHeroGrid(
  const ResourceManager& res,
  const std::vector<Hero>& heroes,
  float y,
  int selectedIndex,
  int draggedIndex = -1
);

void drawDraggedHero(
  const ResourceManager& res, const Hero& hero, Vector2 position, float scale = HERO_DRAG_SCALE
);

} // namespace game::render
