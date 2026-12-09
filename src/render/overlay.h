// src/render/overlay.h — Win/Lose overlay drawing
#pragma once

#include "core/resource.h"
#include "core/types.h"

#include <string>

namespace game::render {

// Computes the shared Win/Lose button bounds for a title. Called from the
// screens' onEnter so hit-testing is correct before the first draw, and from
// drawOverlay so drawn and hit-tested bounds can never diverge (T040).
void layoutOverlayButtons(
  const ResourceManager& res,
  const char* title,
  Button& primaryBtn,
  Button& mainMenuBtn,
  float screenWidth,
  float screenHeight
);

void drawWinOverlay(
  const ResourceManager& res,
  const std::string& heroName,
  int goldEarned,
  int totalGold,
  int score,
  Button& primaryBtn,
  Button& mainMenuBtn,
  float screenWidth,
  float screenHeight
);

void drawLoseOverlay(
  const ResourceManager& res,
  const std::string& heroName,
  int goldEarned,
  int totalGold,
  int score,
  Button& primaryBtn,
  Button& mainMenuBtn,
  float screenWidth,
  float screenHeight
);

} // namespace game::render
