// src/render/hero_draw.cpp — Hero card drawing on the game board

#include "render/hero_draw.h"

#include "core/colors.h"
#include "core/constants.h"
#include "core/res_keys.h"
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
  bool isDragging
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
}

} // namespace game::render
