// src/render/hero_panel.h — Inventory icon strip drawing (bottom of game screen)
#pragma once

#include "core/entities.h"
#include "core/resource.h"
#include "core/types.h"

#include <vector>

namespace game::render {

// Draws up to the first 4 inventory items as aspect-fit icons in a horizontal
// strip starting at (x, y). Display-only: no text, no hit target (T040).
void drawInventoryIcons(
  const ResourceManager& res, const std::vector<Card>& items, float x, float y
);

} // namespace game::render
