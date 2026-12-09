// src/render/hero_draw.cpp — Hero card drawing on the game board

#include "render/hero_draw.h"

#include "core/colors.h"
#include "core/constants.h"
#include "core/res_keys.h"
#include "core/sprite_rects.h"
#include "core/typography.h"
#include "raylib.h"

namespace game::render {

using namespace game;

void drawHeroOnBoard(
  const ResourceManager& res,
  const Hero& hero,
  float x,
  float y,
  float scale,
  bool isReady,
  bool isDragging,
  int healthCurrent,
  int healthMax,
  int shield
) {
  float cardW = static_cast<float>(BOARD_CARD_WIDTH);
  float cardH = static_cast<float>(BOARD_CARD_HEIGHT);
  float drawW = cardW * scale;
  float drawH = cardH * scale;
  float drawX = x - drawW / 2.0f;
  float drawY = y - drawH / 2.0f;

  Color tint = WHITE;

  // Green glow when ready (idle, waiting for drag)
  if (isReady) {
    Color glowColor = Fade(Colors::GoldBg, 0.4f);
    DrawRectangleRec({drawX - 4.0f, drawY - 4.0f, drawW + 8.0f, drawH + 8.0f}, glowColor);
  }

  // Shadow when dragging
  if (isDragging) {
    Color shadow = {0, 0, 0, 120};
    DrawRectangleRec({drawX + 8.0f, drawY + 8.0f, drawW, drawH}, shadow);
  }

  // Card background
  DrawRectangleRec({drawX, drawY, drawW, drawH}, Colors::CardFront);

  // Hero sprite from cards.png atlas
  if (res.hasTex(std::string(TexKeys::Cards))) {
    const Texture2D& cardsTex = res.tex(std::string(TexKeys::Cards));
    Rectangle srcRect = {
      static_cast<float>(hero.spriteX),
      static_cast<float>(hero.spriteY),
      static_cast<float>(CARD_WIDTH),
      static_cast<float>(CARD_HEIGHT)
    };
    float margin = 8.0f;
    float spriteAreaW = drawW - margin * 2;
    float spriteAreaH = drawH - margin * 2;
    float spriteScale = spriteAreaW / static_cast<float>(CARD_WIDTH);
    if (spriteAreaH / static_cast<float>(CARD_HEIGHT) < spriteScale) {
      spriteScale = spriteAreaH / static_cast<float>(CARD_HEIGHT);
    }
    float sprW = static_cast<float>(CARD_WIDTH) * spriteScale;
    float sprH = static_cast<float>(CARD_HEIGHT) * spriteScale;
    float sprX = drawX + (drawW - sprW) / 2.0f;
    float sprY = drawY + (drawH - sprH) / 2.0f;

    Rectangle dstRect = {sprX, sprY, sprW, sprH};
    DrawTexturePro(cardsTex, srcRect, dstRect, {0, 0}, 0.0f, tint);
  }

  // Hero-frame overlay
  if (res.hasTex(std::string(TexKeys::HeroFrame))) {
    const Texture2D& frameTex = res.tex(std::string(TexKeys::HeroFrame));
    Rectangle srcRect = {
      0, 0, static_cast<float>(frameTex.width), static_cast<float>(frameTex.height)
    };
    Rectangle dstRect = {drawX, drawY, drawW, drawH};
    DrawTexturePro(frameTex, srcRect, dstRect, {0, 0}, 0.0f, tint);
  }

  // HP (+ shield) on the card, top-left — replaces the old side panel (T040).
  // Outlined Label text stays readable on the cream card background.
  constexpr float STAT_ICON_SIZE = 12.0f;
  constexpr float STAT_PAD = 6.0f;
  float statX = drawX + STAT_PAD;
  float statY = drawY + STAT_PAD;

  if (res.hasTex(std::string(TexKeys::Icons))) {
    const Texture2D& iconsTex = res.tex(std::string(TexKeys::Icons));
    // The atlas heart is cream-colored for dark backgrounds; tint it red so
    // it reads on the cream hero card (matches the web reference).
    Color heartTint = Colors::HeartRed;
    heartTint.a = tint.a;
    DrawTexturePro(
      iconsTex,
      SpriteRects::Icons::Heart,
      {statX, statY, STAT_ICON_SIZE, STAT_ICON_SIZE},
      {0, 0},
      0.0f,
      heartTint
    );
  }

  char healthText[32];
  snprintf(healthText, sizeof(healthText), "%d/%d", healthCurrent, healthMax);
  drawTextOutlined(
    res,
    TextStyle::Body,
    healthText,
    statX + STAT_ICON_SIZE + 2.0f,
    statY,
    tint,
    Fade(BLACK, tint.a / 255.0f),
    1.0f
  );

  if (shield > 0) {
    char shieldText[32];
    snprintf(shieldText, sizeof(shieldText), "Shield: %d", shield);
    drawTextOutlined(
      res,
      TextStyle::Body,
      shieldText,
      statX,
      statY + STAT_ICON_SIZE + 2.0f,
      tint,
      Fade(BLACK, tint.a / 255.0f),
      1.0f
    );
  }
}

} // namespace game::render
