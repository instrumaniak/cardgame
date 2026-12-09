// src/render/hero_panel.cpp — Hero panel drawing (left side of game screen)

#include "render/hero_panel.h"

#include "core/colors.h"
#include "core/constants.h"
#include "core/res_keys.h"
#include "core/sprite_rects.h"
#include "core/typography.h"
#include "raylib.h"

#include <string>

namespace game::render {

using namespace game;

namespace {

constexpr float PANEL_WIDTH = 260.0f;
constexpr float HERO_ART_X_OFFSET = 90.0f;
constexpr float HERO_ART_Y_OFFSET = 10.0f;
constexpr float HEALTH_BAR_WIDTH = 200.0f;
constexpr float HEALTH_BAR_HEIGHT = 16.0f;
constexpr float SHIELD_BAR_HEIGHT = 12.0f;
constexpr float SECTION_GAP = 12.0f;

constexpr Color HEALTH_GREEN = {76, 175, 80, 255};
constexpr Color HEALTH_YELLOW = {255, 193, 7, 255};
constexpr Color HEALTH_RED = {244, 67, 54, 255};
constexpr Color BAR_BG = {50, 50, 60, 255};
constexpr Color SHIELD_BLUE = {66, 165, 245, 255};

Color healthBarColor(float ratio) {
  if (ratio > 0.6f)
    return HEALTH_GREEN;
  if (ratio > 0.3f)
    return HEALTH_YELLOW;
  return HEALTH_RED;
}

} // anonymous namespace

void drawHeroPanel(
  const ResourceManager& res, const PlayerState& player, const Hero& hero, float x, float y
) {
  // Panel background
  DrawRectangleRec({x, y, PANEL_WIDTH, DESIGN_HEIGHT - y}, Colors::DarkBg);

  float cursorY = y + HERO_ART_Y_OFFSET;

  // Hero card art
  if (res.hasTex(std::string(TexKeys::Cards))) {
    const Texture2D& cardsTex = res.tex(std::string(TexKeys::Cards));
    Rectangle srcRect = {
      static_cast<float>(hero.spriteX),
      static_cast<float>(hero.spriteY),
      static_cast<float>(CARD_WIDTH),
      static_cast<float>(CARD_HEIGHT)
    };
    Rectangle destRect = {
      x + HERO_ART_X_OFFSET,
      cursorY,
      static_cast<float>(CARD_WIDTH),
      static_cast<float>(CARD_HEIGHT)
    };
    DrawTexturePro(cardsTex, srcRect, destRect, {0, 0}, 0.0f, WHITE);
  }

  // Hero-frame overlay
  if (res.hasTex(std::string(TexKeys::HeroFrame))) {
    const Texture2D& frameTex = res.tex(std::string(TexKeys::HeroFrame));
    Rectangle srcRect = {
      0, 0, static_cast<float>(frameTex.width), static_cast<float>(frameTex.height)
    };
    Rectangle destRect = {
      x + HERO_ART_X_OFFSET,
      cursorY,
      static_cast<float>(CARD_WIDTH),
      static_cast<float>(CARD_HEIGHT)
    };
    DrawTexturePro(frameTex, srcRect, destRect, {0, 0}, 0.0f, WHITE);
  }

  cursorY += CARD_HEIGHT + SECTION_GAP;

  // Hero name
  const char* nameText = hero.name.c_str();
  Vector2 nameSize = measureText(res, TextStyle::Body, nameText);
  drawText(res, TextStyle::Body, nameText, x + (PANEL_WIDTH - nameSize.x) / 2, cursorY, WHITE);
  cursorY += 28 + SECTION_GAP;

  // Health bar
  float healthRatio = (player.health.max > 0) ? static_cast<float>(player.health.current) /
                                                  static_cast<float>(player.health.max)
                                              : 0.0f;
  if (healthRatio < 0.0f)
    healthRatio = 0.0f;
  if (healthRatio > 1.0f)
    healthRatio = 1.0f;

  float barX = x + (PANEL_WIDTH - HEALTH_BAR_WIDTH) / 2;

  DrawRectangleRec({barX, cursorY, HEALTH_BAR_WIDTH, HEALTH_BAR_HEIGHT}, BAR_BG);
  DrawRectangleRec(
    {barX, cursorY, HEALTH_BAR_WIDTH * healthRatio, HEALTH_BAR_HEIGHT}, healthBarColor(healthRatio)
  );

  char healthText[32];
  snprintf(healthText, sizeof(healthText), "%d/%d", player.health.current, player.health.max);
  Vector2 healthSize = measureText(res, TextStyle::Label, healthText);
  drawText(
    res,
    TextStyle::Label,
    healthText,
    barX + (HEALTH_BAR_WIDTH - healthSize.x) / 2,
    cursorY + 1,
    WHITE
  );

  cursorY += HEALTH_BAR_HEIGHT + SECTION_GAP;

  // Shield indicator
  if (player.shield.value > 0) {
    float shieldBarWidth = HEALTH_BAR_WIDTH * 0.6f;
    float barSX = x + (PANEL_WIDTH - shieldBarWidth) / 2;

    DrawRectangleRec({barSX, cursorY, shieldBarWidth, SHIELD_BAR_HEIGHT}, BAR_BG);
    DrawRectangleRec({barSX, cursorY, shieldBarWidth, SHIELD_BAR_HEIGHT}, SHIELD_BLUE);

    char shieldText[32];
    snprintf(shieldText, sizeof(shieldText), "Shield: %d", player.shield.value);
    Vector2 shieldSize = measureText(res, TextStyle::Label, shieldText);
    drawText(
      res,
      TextStyle::Label,
      shieldText,
      barSX + (shieldBarWidth - shieldSize.x) / 2,
      cursorY + 1,
      WHITE
    );

    cursorY += SHIELD_BAR_HEIGHT + SECTION_GAP;
  }

  // Inventory — anchored to the bottom, with names and effects like the web.
  constexpr float INVENTORY_TOP = DESIGN_HEIGHT - 210.0f;
  constexpr float INVENTORY_BOX_H = 176.0f;
  constexpr float SMALL_ICON = 12.0f;
  constexpr int MAX_VISIBLE_ITEMS = 4;

  drawText(res, TextStyle::Body, "Inventory", x + 8.0f, INVENTORY_TOP - 24.0f, Colors::BodyGold);

  char goldText[32];
  snprintf(goldText, sizeof(goldText), "%d", player.gold.amount);
  Vector2 goldSize = measureText(res, TextStyle::Label, goldText);
  float goldX = x + PANEL_WIDTH - 8.0f - goldSize.x - SMALL_ICON - 4.0f;
  float resourceY = INVENTORY_TOP - 22.0f;
  drawText(res, TextStyle::Label, goldText, goldX, resourceY, Colors::BodyGold);
  if (res.hasTex(std::string(TexKeys::Icons))) {
    const Texture2D& icons = res.tex(std::string(TexKeys::Icons));
    DrawTexturePro(
      icons,
      SpriteRects::Icons::Heart,
      {goldX + goldSize.x + 4.0f, resourceY, SMALL_ICON, SMALL_ICON},
      {0, 0},
      0.0f,
      WHITE
    );
  }

  DrawRectangleRec({x + 8.0f, INVENTORY_TOP, PANEL_WIDTH - 16.0f, INVENTORY_BOX_H}, Colors::DarkBg);
  DrawRectangleLinesEx(
    {x + 8.0f, INVENTORY_TOP, PANEL_WIDTH - 16.0f, INVENTORY_BOX_H}, 2.0f, Colors::BodyGold
  );

  const auto& items = player.inventory.items;
  float itemY = INVENTORY_TOP + 8.0f;
  for (int i = 0; i < static_cast<int>(items.size()) && i < MAX_VISIBLE_ITEMS; ++i) {
    const Card& item = items[i];
    if (res.hasTex(std::string(TexKeys::Cards)) && item.spriteW > 0 && item.spriteH > 0) {
      const Texture2D& cardsTex = res.tex(std::string(TexKeys::Cards));
      Rectangle src = {
        static_cast<float>(item.spriteX),
        static_cast<float>(item.spriteY),
        static_cast<float>(item.spriteW),
        static_cast<float>(item.spriteH)
      };
      DrawTexturePro(cardsTex, src, {x + 14.0f, itemY, 20.0f, 20.0f}, {0, 0}, 0.0f, WHITE);
    }

    drawText(res, TextStyle::Label, item.name.c_str(), x + 40.0f, itemY, WHITE);

    std::string effect = item.description;
    bool truncated = false;
    while (!effect.empty() &&
           measureText(res, TextStyle::Label, (effect + "...").c_str()).x > PANEL_WIDTH - 60.0f) {
      effect.pop_back();
      truncated = true;
    }
    if (truncated) {
      effect += "...";
    }
    drawText(
      res, TextStyle::Label, effect.c_str(), x + 40.0f, itemY + 14.0f, Colors::DescriptionText
    );
    itemY += 36.0f;
  }
}

} // namespace game::render
