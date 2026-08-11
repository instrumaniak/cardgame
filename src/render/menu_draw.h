// src/render/menu_draw.h — HOME screen menu drawing (title, hero grid, start button, gold)
#pragma once

#include "core/resource.h"
#include "core/types.h"

#include <vector>

namespace game::render {

void drawMenuBar(const ResourceManager& res, float screenWidth);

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
  const Account& account,
  float screenWidth,
  float y,
  int selectedIndex,
  int draggedIndex = -1
);

void drawStartButton(const ResourceManager& res, const Button& btn);

void drawGoldDisplay(const ResourceManager& res, int gold);

void drawDraggedHero(const ResourceManager& res, const Hero& hero, Vector2 position);

} // namespace game::render
