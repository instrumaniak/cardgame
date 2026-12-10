// src/core/typography.h — Centralized typography system with typed text styles
#pragma once

#include "raylib.h"

namespace game {

class ResourceManager;

namespace render {

enum class TextStyle {
  Title,     // PearSoda 64px — end-game titles
  HomeTitle, // Zepto 32px — home screen title
  Heading,   // Zepto 24px — subtitles, section headers
  Body,      // Zepto 16px — default text
  CardStat,  // PearSoda 32px — card values, hero stats
  CardName,  // PearSoda 20px — board card names (T041, web .card .name)
  Label,     // Zepto 12px — small UI text
};

void drawText(
  const ResourceManager& res, TextStyle style, const char* text, float x, float y, Color color
);

void drawTextOutlined(
  const ResourceManager& res,
  TextStyle style,
  const char* text,
  float x,
  float y,
  Color fillColor,
  Color outlineColor,
  float outlineThickness = 1.0f
);

Vector2 measureText(const ResourceManager& res, TextStyle style, const char* text);

// Scaled variants (T044 hero gain feedback: web scales the HP/shield
// readout to 1.25x). Scale is relative to the style's base font size.
void drawTextScaled(
  const ResourceManager& res,
  TextStyle style,
  const char* text,
  float x,
  float y,
  Color color,
  float scale
);
Vector2
measureTextScaled(const ResourceManager& res, TextStyle style, const char* text, float scale);

} // namespace render
} // namespace game
