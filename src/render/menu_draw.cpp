// src/render/menu_draw.cpp — HOME screen menu drawing implementation
//
// T041: hero surfaces delegate to render::drawHeroCardFront (hero_draw.cpp)
// so grid, drop slot, and drag ghost render the identical web hero card.

#include "render/menu_draw.h"

#include "core/colors.h"
#include "core/constants.h"
#include "core/res_keys.h"
#include "core/sprite_rects.h"
#include "core/typography.h"
#include "raylib.h"
#include "render/hero_draw.h"

#include <cmath>

namespace game::render {

using namespace game;

namespace {

constexpr float HIGHLIGHT_BORDER = 3.0f;
constexpr float HEART_ICON_SIZE = 12.0f;

void drawFullRectTexture(
  const ResourceManager& res, std::string_view key, float x, float y, float w, float h, Color tint
) {
  if (!res.hasTex(std::string(key))) {
    return;
  }
  const Texture2D& tex = res.tex(std::string(key));
  Rectangle srcRect = {0, 0, static_cast<float>(tex.width), static_cast<float>(tex.height)};
  DrawTexturePro(tex, srcRect, {x, y, w, h}, {0, 0}, 0.0f, tint);
}

} // anonymous namespace

void drawMenuBar(const ResourceManager& res, float screenWidth, int gold) {
  DrawRectangleRec({0, 0, screenWidth, MENU_BAR_H}, Colors::MenuBg);

  // Gold indicator with heart icon (top-left)
  char goldText[32];
  snprintf(goldText, sizeof(goldText), "%d", gold);
  Vector2 goldSize = measureText(res, TextStyle::Label, goldText);
  float goldY = (MENU_BAR_H - goldSize.y) / 2.0f;
  float goldX = 16.0f;
  drawText(res, TextStyle::Label, goldText, goldX, goldY, Colors::BodyGold);

  // Heart icon next to gold
  if (res.hasTex(std::string(TexKeys::Icons))) {
    const Texture2D& iconsTex = res.tex(std::string(TexKeys::Icons));
    float heartX = goldX + goldSize.x + 4.0f;
    float heartY = (MENU_BAR_H - HEART_ICON_SIZE) / 2.0f;
    Rectangle dstRect = {heartX, heartY, HEART_ICON_SIZE, HEART_ICON_SIZE};
    DrawTexturePro(iconsTex, SpriteRects::Icons::Heart, dstRect, {0, 0}, 0.0f, WHITE);
  }

  // Language indicator (top-right)
  const char* langLabel = "EN FR";
  Vector2 langSize = measureText(res, TextStyle::Label, langLabel);
  float langX = screenWidth - langSize.x - 16.0f;
  float langY = (MENU_BAR_H - langSize.y) / 2.0f;
  drawText(res, TextStyle::Label, langLabel, langX, langY, Colors::BodyGold);
}

void drawHomeTitle(const ResourceManager& res, float screenWidth) {
  // Text, font, size and vertical order mirror the web reference.
  const char* title = "Drop the volunteer";
  Vector2 titleSize = measureText(res, TextStyle::HomeTitle, title);
  float titleX = (screenWidth - titleSize.x) / 2.0f;
  drawText(res, TextStyle::HomeTitle, title, titleX, HOME_TITLE_Y, Colors::BodyGold);

  const char* subtitle = "into the abyss";
  Vector2 subSize = measureText(res, TextStyle::Body, subtitle);
  float subX = (screenWidth - subSize.x) / 2.0f;
  float subY = HOME_TITLE_Y + titleSize.y + 2.0f;
  drawText(res, TextStyle::Body, subtitle, subX, subY, Colors::BodyGold);
}

void drawDropCard(
  const ResourceManager& res,
  float pulseTime,
  float screenWidth,
  float y,
  const Hero* selectedHero,
  bool isDragHover
) {
  // Web home_drop_frame pulses only the deco layer (:after scale->.9),
  // not the whole slot or the filled hero (T044).
  float pulse = 1.0f - 0.1f * fabsf(sinf(pulseTime * 3.14159f / 1.5f));

  float dropW = DROP_CARD_W;
  float dropH = DROP_CARD_H;
  float dropX = (screenWidth - dropW) / 2.0f;
  float dropY = y;

  if (selectedHero) {
    // Filled slot shows the full hero card front (web parity, T041).
    drawHeroCardFront(
      res,
      *selectedHero,
      {dropX, dropY, dropW, dropH},
      selectedHero->lifeMax,
      selectedHero->lifeMax,
      selectedHero->shield
    );
  } else {
    // Placeholder: dark card with the pulsing no-value deco frame.
    DrawRectangleRounded(
      {dropX, dropY, dropW, dropH}, CARD_ROUNDNESS, CARD_SEGMENTS, Colors::DarkBg
    );
    float decoW = dropW * pulse;
    float decoH = dropH * pulse;
    drawFullRectTexture(
      res,
      TexKeys::CardBgDecoNoValue,
      dropX + (dropW - decoW) / 2.0f,
      dropY + (dropH - decoH) / 2.0f,
      decoW,
      decoH,
      WHITE
    );
  }

  // Drag-hover highlight (orange overlay, drawn last so it stays visible)
  if (isDragHover) {
    DrawRectangleRounded(
      {dropX, dropY, dropW, dropH},
      CARD_ROUNDNESS,
      CARD_SEGMENTS,
      Fade(Colors::DropHighlight, 0.35f)
    );
  }
}

void drawHeroGrid(
  const ResourceManager& res,
  const std::vector<Hero>& heroes,
  float y,
  int selectedIndex,
  int draggedIndex
) {
  // Shared origin constant (also used for home-screen hit-testing, T040).
  float startX = HOME_GRID_X;

  for (int i = 0; i < HERO_GRID_ROWS * HERO_GRID_COLS; ++i) {
    if (i >= static_cast<int>(heroes.size()))
      break;

    const Hero& hero = heroes[i];
    int col = i % HERO_GRID_COLS;
    int row = i / HERO_GRID_COLS;

    float cardX = startX + col * (HOME_HERO_CARD_W + HERO_GRID_GAP);
    float cardY = y + row * (HOME_HERO_CARD_H + HERO_GRID_GAP);
    Rectangle cardRect = {cardX, cardY, HOME_HERO_CARD_W, HOME_HERO_CARD_H};

    bool isLocked = hero.locked;
    bool isSelected = (i == selectedIndex);
    bool isDragged = (i == draggedIndex);

    if (isDragged)
      continue;

    // Shared hero card front; locked heroes render faded under the unlock
    // overlay (web: .home-hero-wrap .hero opacity .25).
    drawHeroCardFront(
      res, hero, cardRect, hero.lifeMax, hero.lifeMax, hero.shield, isLocked ? 0.35f : 1.0f
    );

    // Locked overlay
    if (isLocked) {
      DrawRectangleRounded(cardRect, CARD_ROUNDNESS, CARD_SEGMENTS, Colors::UnlockOverlay);

      // "Unlock" text centered
      const char* lockText = "Unlock";
      Vector2 lockSize = measureText(res, TextStyle::Label, lockText);
      float lockX = cardX + (HOME_HERO_CARD_W - lockSize.x) / 2.0f;
      float lockY = cardY + (HOME_HERO_CARD_H - lockSize.y) / 2.0f - 10.0f;
      drawTextOutlined(res, TextStyle::Label, lockText, lockX, lockY, WHITE, BLACK, 1.0f);

      // Cost text with heart icon below
      char costText[32];
      snprintf(costText, sizeof(costText), "%d", hero.cost);
      Vector2 costSize = measureText(res, TextStyle::Label, costText);
      float costX = cardX + (HOME_HERO_CARD_W - costSize.x - HEART_ICON_SIZE - 4.0f) / 2.0f;
      float costY = lockY + 16.0f;
      drawTextOutlined(
        res, TextStyle::Label, costText, costX, costY, Colors::BodyGold, BLACK, 1.0f
      );

      // Heart icon next to cost
      if (res.hasTex(std::string(TexKeys::Icons))) {
        const Texture2D& iconsTex = res.tex(std::string(TexKeys::Icons));
        float heartX = costX + costSize.x + 4.0f;
        float heartY = costY;
        Rectangle dstRect = {heartX, heartY, HEART_ICON_SIZE, HEART_ICON_SIZE};
        DrawTexturePro(iconsTex, SpriteRects::Icons::Heart, dstRect, {0, 0}, 0.0f, WHITE);
      }
    }

    // Selected highlight border
    if (isSelected && !isLocked && !isDragged) {
      DrawRectangleLinesEx(
        {cardX - HIGHLIGHT_BORDER,
         cardY - HIGHLIGHT_BORDER,
         HOME_HERO_CARD_W + HIGHLIGHT_BORDER * 2,
         HOME_HERO_CARD_H + HIGHLIGHT_BORDER * 2},
        HIGHLIGHT_BORDER,
        Colors::BodyGold
      );
    }
  }
}

void drawDraggedHero(const ResourceManager& res, const Hero& hero, Vector2 position, float scale) {
  float drawW = HOME_HERO_CARD_W * scale;
  float drawH = HOME_HERO_CARD_H * scale;
  float drawX = position.x - drawW / 2.0f;
  float drawY = position.y - drawH / 2.0f;

  // Drop shadow
  DrawRectangleRounded(
    {drawX + 8.0f, drawY + 8.0f, drawW, drawH}, CARD_ROUNDNESS, CARD_SEGMENTS, Fade(BLACK, 0.3f)
  );

  drawHeroCardFront(
    res, hero, {drawX, drawY, drawW, drawH}, hero.lifeMax, hero.lifeMax, hero.shield
  );
}

} // namespace game::render
