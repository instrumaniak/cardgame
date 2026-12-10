// src/render/hero_draw.cpp — Hero card drawing (home grid + on-board hero)
//
// T041: one shared card-front rendering for every hero surface. Layer order
// and metrics mirror the web .hero .card-front (128x168 base): bg inset 3px,
// illustration (per-hero CSS transform, clipped), frame, then the value
// readout (heart icon, red current HP, raised grey /max) and shield stat.

#include "render/hero_draw.h"

#include "core/colors.h"
#include "core/constants.h"
#include "core/res_keys.h"
#include "core/sprite_rects.h"
#include "core/sprite_transforms.h"
#include "core/typography.h"
#include "raylib.h"

namespace game::render {

using namespace game;

namespace {

constexpr float WEB_HERO_W = 128.0f;

void drawFullRectTexture(
  const ResourceManager& res, std::string_view key, Rectangle dstRect, Color tint
) {
  if (!res.hasTex(std::string(key))) {
    return;
  }
  const Texture2D& tex = res.tex(std::string(key));
  Rectangle srcRect = {0, 0, static_cast<float>(tex.width), static_cast<float>(tex.height)};
  DrawTexturePro(tex, srcRect, dstRect, {0, 0}, 0.0f, tint);
}

} // anonymous namespace

void drawHeroCardFront(
  const ResourceManager& res,
  const Hero& hero,
  Rectangle cardRect,
  int healthCurrent,
  int healthMax,
  int shield,
  float opacity
) {
  const float sf = cardRect.width / WEB_HERO_W;
  const float x = cardRect.x;
  const float y = cardRect.y;
  const float w = cardRect.width;
  const float h = cardRect.height;

  Color tint = WHITE;
  tint.a = static_cast<unsigned char>(opacity * 255.0f);

  // 1. Cream background, inset 3px (web .hero .card-front .bg).
  DrawRectangleRounded(
    {x + 3.0f * sf, y + 3.0f * sf, w - 6.0f * sf, h - 6.0f * sf},
    CARD_ROUNDNESS,
    CARD_SEGMENTS,
    Fade(Colors::CardFront, opacity)
  );

  // 2. Illustration: real per-hero rect (fallback for synthetic heroes),
  //    web per-hero transform, clipped to the inset-3px box.
  int srcW = hero.spriteW > 0 ? hero.spriteW : CARD_WIDTH;
  int srcH = hero.spriteH > 0 ? hero.spriteH : CARD_HEIGHT;
  if (res.hasTex(std::string(TexKeys::Cards))) {
    const Texture2D& cardsTex = res.tex(std::string(TexKeys::Cards));
    IllustrationTransform tform = heroIllustrationTransform(hero.slug);

    float clipX = x + 3.0f * sf;
    float clipY = y + 3.0f * sf;
    float clipW = w - 6.0f * sf;
    float clipH = h - 6.0f * sf;

    float dstW = static_cast<float>(srcW) * tform.scale * sf;
    float dstH = static_cast<float>(srcH) * tform.scale * sf;
    // CSS left/top:50% anchors the box corner at the container centre, so
    // the displayed centre offset is (0.5 + translate) of unscaled size.
    float centerX =
      clipX + clipW / 2.0f + (0.5f + tform.translateXPct) * static_cast<float>(srcW) * sf;
    float centerY =
      clipY + clipH / 2.0f + (0.5f + tform.translateYPct) * static_cast<float>(srcH) * sf;
    Rectangle dstRect = {centerX - dstW / 2.0f, centerY - dstH / 2.0f, dstW, dstH};
    Rectangle srcRect = {
      static_cast<float>(hero.spriteX),
      static_cast<float>(hero.spriteY),
      tform.flipX ? -static_cast<float>(srcW) : static_cast<float>(srcW),
      static_cast<float>(srcH)
    };

    BeginScissorMode(
      static_cast<int>(clipX),
      static_cast<int>(clipY),
      static_cast<int>(clipW),
      static_cast<int>(clipH)
    );
    DrawTexturePro(cardsTex, srcRect, dstRect, {0, 0}, 0.0f, tint);
    EndScissorMode();
  }

  // 3. Hero frame overlay (web draws it over the illustration).
  drawFullRectTexture(res, TexKeys::HeroFrame, cardRect, tint);

  // 4. HP readout: heart icon + red current (PearSoda) + raised grey /max.
  float heartX = x + 12.0f * sf;
  float heartY = y + 13.0f * sf;
  float heartSize = 14.0f * sf;
  if (res.hasTex(std::string(TexKeys::Icons))) {
    const Texture2D& iconsTex = res.tex(std::string(TexKeys::Icons));
    Color heartTint = Colors::HeartRed;
    heartTint.a = tint.a;
    DrawTexturePro(
      iconsTex,
      SpriteRects::Icons::Heart,
      {heartX, heartY, heartSize, heartSize},
      {0, 0},
      0.0f,
      heartTint
    );
  }

  char healthText[32];
  snprintf(healthText, sizeof(healthText), "%d", healthCurrent);
  float healthX = x + 30.0f * sf;
  drawText(
    res, TextStyle::CardStat, healthText, healthX, y + 8.0f * sf, Fade(Colors::HealBg, opacity)
  );

  char maxText[32];
  snprintf(maxText, sizeof(maxText), "/%d", healthMax);
  Vector2 healthSize = measureText(res, TextStyle::CardStat, healthText);
  drawText(
    res,
    TextStyle::CardName,
    maxText,
    healthX + healthSize.x + 2.0f * sf,
    y + 6.0f * sf,
    Fade(Colors::SmallStatGray, opacity)
  );

  // 5. Shield stat (web .shield): shield glyph + grey number under the HP.
  if (shield > 0) {
    float shieldX = x + 12.0f * sf;
    float shieldY = y + 32.0f * sf;
    float shieldIcon = 18.0f * sf;
    if (res.hasTex(std::string(TexKeys::ShieldStat))) {
      const Texture2D& shieldTex = res.tex(std::string(TexKeys::ShieldStat));
      Rectangle srcRect = {
        0, 0, static_cast<float>(shieldTex.width), static_cast<float>(shieldTex.height)
      };
      DrawTexturePro(
        shieldTex, srcRect, {shieldX, shieldY, shieldIcon, shieldIcon}, {0, 0}, 0.0f, tint
      );
    }
    char shieldText[32];
    snprintf(shieldText, sizeof(shieldText), "%d", shield);
    drawText(
      res,
      TextStyle::CardStat,
      shieldText,
      shieldX + shieldIcon + 4.0f * sf,
      shieldY,
      Fade(Colors::ShieldBg, opacity)
    );
  }
}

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

  // Green glow when ready (idle, waiting for drag)
  if (isReady) {
    DrawRectangleRounded(
      {drawX - 4.0f, drawY - 4.0f, drawW + 8.0f, drawH + 8.0f},
      CARD_ROUNDNESS,
      CARD_SEGMENTS,
      Fade(Colors::GoldBg, 0.4f)
    );
  }

  // Shadow when dragging
  if (isDragging) {
    Color shadow = {0, 0, 0, 120};
    DrawRectangleRounded(
      {drawX + 8.0f, drawY + 8.0f, drawW, drawH}, CARD_ROUNDNESS, CARD_SEGMENTS, shadow
    );
  }

  drawHeroCardFront(res, hero, {drawX, drawY, drawW, drawH}, healthCurrent, healthMax, shield);
}

} // namespace game::render
