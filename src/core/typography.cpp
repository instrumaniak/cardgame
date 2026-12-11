// src/core/typography.cpp — Typography system implementation

#include "core/typography.h"

#include "core/res_keys.h"
#include "core/resource.h"
#include "raylib.h"

namespace game::render {

namespace {

struct StyleDef {
  std::string_view fontKey;
  float fontSize;
};

StyleDef getStyleDef(TextStyle style) {
  switch (style) {
  case TextStyle::Title:
    return {FntKeys::AlegreyaBold, 64.0f};
  case TextStyle::HomeTitle:
    return {FntKeys::AlegreyaBold, 36.0f};
  case TextStyle::Heading:
    return {FntKeys::AlegreyaBold, 24.0f};
  case TextStyle::Body:
    return {FntKeys::AlegreyaRegular, 18.0f};
  case TextStyle::CardStat:
    return {FntKeys::AlegreyaBold, 32.0f};
  case TextStyle::CardName:
    return {FntKeys::AlegreyaBold, 18.0f};
  case TextStyle::Label:
    return {FntKeys::AlegreyaBold, 14.0f};
  }
  return {FntKeys::AlegreyaRegular, 18.0f};
}

} // anonymous namespace

void drawText(
  const ResourceManager& res, TextStyle style, const char* text, float x, float y, Color color
) {
  StyleDef def = getStyleDef(style);
  if (!res.hasFnt(std::string(def.fontKey))) {
    return;
  }
  const Font& font = res.fnt(std::string(def.fontKey));
  DrawTextEx(font, text, {x, y}, def.fontSize, 0.0f, color);
}

void drawTextOutlined(
  const ResourceManager& res,
  TextStyle style,
  const char* text,
  float x,
  float y,
  Color fillColor,
  Color outlineColor,
  float outlineThickness
) {
  StyleDef def = getStyleDef(style);
  if (!res.hasFnt(std::string(def.fontKey))) {
    return;
  }
  const Font& font = res.fnt(std::string(def.fontKey));

  // 8-directional outline
  for (int dy = -1; dy <= 1; ++dy) {
    for (int dx = -1; dx <= 1; ++dx) {
      if (dx == 0 && dy == 0)
        continue;
      DrawTextEx(
        font,
        text,
        {x + dx * outlineThickness, y + dy * outlineThickness},
        def.fontSize,
        0.0f,
        outlineColor
      );
    }
  }

  // Fill text on top
  DrawTextEx(font, text, {x, y}, def.fontSize, 0.0f, fillColor);
}

Vector2 measureText(const ResourceManager& res, TextStyle style, const char* text) {
  StyleDef def = getStyleDef(style);
  if (!res.hasFnt(std::string(def.fontKey))) {
    return {0.0f, 0.0f};
  }
  const Font& font = res.fnt(std::string(def.fontKey));
  return MeasureTextEx(font, text, def.fontSize, 0.0f);
}

void drawTextScaled(
  const ResourceManager& res,
  TextStyle style,
  const char* text,
  float x,
  float y,
  Color color,
  float scale
) {
  StyleDef def = getStyleDef(style);
  if (!res.hasFnt(std::string(def.fontKey))) {
    return;
  }
  const Font& font = res.fnt(std::string(def.fontKey));
  DrawTextEx(font, text, {x, y}, def.fontSize * scale, 0.0f, color);
}

Vector2
measureTextScaled(const ResourceManager& res, TextStyle style, const char* text, float scale) {
  StyleDef def = getStyleDef(style);
  if (!res.hasFnt(std::string(def.fontKey))) {
    return {0.0f, 0.0f};
  }
  const Font& font = res.fnt(std::string(def.fontKey));
  return MeasureTextEx(font, text, def.fontSize * scale, 0.0f);
}

} // namespace game::render
