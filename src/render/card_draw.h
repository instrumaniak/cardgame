// src/render/card_draw.h — Card face-up and face-down drawing functions
#pragma once

#include "core/resource.h"
#include "core/types.h"

#include <vector>

namespace game::render {

// `items` is the player's inventory, used only to display the web badge's
// modifier-adjusted value (T041); pass an empty vector when unknown.
void drawCard(
  const ResourceManager& res,
  const Card& card,
  float x,
  float y,
  float w,
  float h,
  bool revealed,
  const std::vector<Card>& items,
  float opacity = 1.0f
);
void drawCardBack(const ResourceManager& res, float x, float y, float w, float h);

} // namespace game::render
