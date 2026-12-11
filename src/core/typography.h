// src/core/typography.h — Centralized typography system with typed text styles
#pragma once

#include "raylib.h"

namespace game {

class ResourceManager;

namespace render {

enum class TextStyle {
  Title,     // Alegreya Bold 64px — end-game titles
  HomeTitle, // Alegreya Bold 36px — home screen title
  Heading,   // Alegreya Bold 24px — subtitles, section headers
  Body,      // Alegreya Regular 18px — default text
  CardStat,  // Alegreya Bold 32px — card values, hero stats
  CardName,  // Alegreya Bold 18px — board card names (T041, web .card .name)
  Label,     // Alegreya Bold 14px — small UI text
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
