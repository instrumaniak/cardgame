// src/render/menu_draw.cpp — HOME screen menu drawing implementation

#include "render/menu_draw.h"

#include "core/colors.h"
#include "core/constants.h"
#include "core/res_keys.h"
#include "core/typography.h"
#include "raylib.h"

#include <cmath>

namespace game::render {

using namespace game;

namespace {

constexpr float HERO_ART_MARGIN = 8.0f;
constexpr float HIGHLIGHT_BORDER = 3.0f;
constexpr float DROP_CARD_ART_MARGIN = 10.0f;

} // anonymous namespace

void drawMenuBar(const ResourceManager& res, float screenWidth) {
  DrawRectangleRec({0, 0, screenWidth, MENU_BAR_H}, Colors::MenuBg);

  // Gold indicator (top-right)
  const char* goldLabel = "GOLD";
  Vector2 goldSize = measureText(res, TextStyle::Label, goldLabel);
  float goldX = screenWidth - goldSize.x - 16.0f;
  float goldY = (MENU_BAR_H - goldSize.y) / 2.0f;
  drawText(res, TextStyle::Label, goldLabel, goldX, goldY, Colors::BodyGold);

  // Language indicator (top-left)
  const char* langLabel = "EN";
  Vector2 langSize = measureText(res, TextStyle::Label, langLabel);
  float langX = 16.0f;
  float langY = (MENU_BAR_H - langSize.y) / 2.0f;
  drawText(res, TextStyle::Label, langLabel, langX, langY, Colors::BodyGold);
}

void drawHomeTitle(const ResourceManager& res, float screenWidth) {
  const char* title = "Drop the Volunteer";
  Vector2 titleSize = measureText(res, TextStyle::HomeTitle, title);
  float titleX = (screenWidth - titleSize.x) / 2.0f;
  float titleY = MENU_BAR_H + 20.0f;
  drawText(res, TextStyle::HomeTitle, title, titleX, titleY, Colors::BodyGold);

  const char* subtitle = "A card dungeon crawler";
  Vector2 subSize = measureText(res, TextStyle::Label, subtitle);
  float subX = (screenWidth - subSize.x) / 2.0f;
  float subY = titleY + titleSize.y + 4.0f;
  drawText(res, TextStyle::Label, subtitle, subX, subY, Colors::DescriptionText);
}

void drawDropCard(
  const ResourceManager& res,
  float pulseTime,
  float screenWidth,
  float y,
  const Hero* selectedHero,
  bool isDragHover
) {
  float pulse = 1.0f - 0.1f * fabsf(sinf(pulseTime * 3.14159f / 1.5f));

  float dropW = DROP_CARD_W * pulse;
  float dropH = DROP_CARD_H * pulse;
  float dropX = (screenWidth - dropW) / 2.0f;
  float dropY = y + (DROP_CARD_H - dropH) / 2.0f;

  // Card background
  DrawRectangleRec({dropX, dropY, dropW, dropH}, Colors::DarkBg);

  if (selectedHero) {
    // Draw selected hero art in the drop slot
    if (res.hasTex(std::string(TexKeys::Cards))) {
      const Texture2D& cardsTex = res.tex(std::string(TexKeys::Cards));
      Rectangle srcRect = {
        static_cast<float>(selectedHero->spriteX),
        static_cast<float>(selectedHero->spriteY),
        static_cast<float>(CARD_WIDTH),
        static_cast<float>(CARD_HEIGHT)
      };

      float spriteW = dropW - DROP_CARD_ART_MARGIN * 2;
      float spriteH = dropH - DROP_CARD_ART_MARGIN * 2;
      float spriteX = dropX + DROP_CARD_ART_MARGIN;
      float spriteY = dropY + DROP_CARD_ART_MARGIN;

      Rectangle dstRect = {spriteX, spriteY, spriteW, spriteH};
      DrawTexturePro(cardsTex, srcRect, dstRect, {0, 0}, 0.0f, WHITE);
    }

    // Hero-frame overlay
    if (res.hasTex(std::string(TexKeys::HeroFrame))) {
      const Texture2D& frameTex = res.tex(std::string(TexKeys::HeroFrame));
      Rectangle srcRect = {
        0, 0, static_cast<float>(frameTex.width), static_cast<float>(frameTex.height)
      };
      Rectangle dstRect = {dropX, dropY, dropW, dropH};
      DrawTexturePro(frameTex, srcRect, dstRect, {0, 0}, 0.0f, WHITE);
    }

    // Hero name at bottom of drop card
    Vector2 nameSize = measureText(res, TextStyle::Label, selectedHero->name.c_str());
    float nameX = dropX + (dropW - nameSize.x) / 2.0f;
    float nameY = dropY + dropH - 18.0f;
    drawTextOutlined(
      res, TextStyle::Label, selectedHero->name.c_str(), nameX, nameY, WHITE, BLACK, 1.0f
    );
  } else {
    // Placeholder card sprite (first card in cards.png)
    if (res.hasTex(std::string(TexKeys::Cards))) {
      const Texture2D& cardsTex = res.tex(std::string(TexKeys::Cards));
      Rectangle srcRect = {0, 0, static_cast<float>(CARD_WIDTH), static_cast<float>(CARD_HEIGHT)};

      float spriteW = dropW - DROP_CARD_ART_MARGIN * 2;
      float spriteH = dropH - DROP_CARD_ART_MARGIN * 2;
      float spriteX = dropX + DROP_CARD_ART_MARGIN;
      float spriteY = dropY + DROP_CARD_ART_MARGIN;

      Rectangle dstRect = {spriteX, spriteY, spriteW, spriteH};
      DrawTexturePro(cardsTex, srcRect, dstRect, {0, 0}, 0.0f, WHITE);
    }

    // Frame overlay
    if (res.hasTex(std::string(TexKeys::HeroFrame))) {
      const Texture2D& frameTex = res.tex(std::string(TexKeys::HeroFrame));
      Rectangle srcRect = {
        0, 0, static_cast<float>(frameTex.width), static_cast<float>(frameTex.height)
      };
      Rectangle dstRect = {dropX, dropY, dropW, dropH};
      DrawTexturePro(frameTex, srcRect, dstRect, {0, 0}, 0.0f, WHITE);
    }
  }

  // Drag-hover highlight (orange overlay, drawn last so it stays visible)
  if (isDragHover) {
    DrawRectangleRec({dropX, dropY, dropW, dropH}, Fade(Colors::DropHighlight, 0.35f));
  }
}

void drawHeroGrid(
  const ResourceManager& res,
  const std::vector<Hero>& heroes,
  const Account& account,
  float screenWidth,
  float y,
  int selectedIndex,
  int draggedIndex
) {
  (void)account;

  float totalW = HERO_GRID_COLS * HOME_HERO_CARD_W + (HERO_GRID_COLS - 1) * HERO_GRID_GAP;
  float startX = (screenWidth - totalW) / 2.0f;

  for (int i = 0; i < HERO_GRID_ROWS * HERO_GRID_COLS; ++i) {
    if (i >= static_cast<int>(heroes.size()))
      break;

    const Hero& hero = heroes[i];
    int col = i % HERO_GRID_COLS;
    int row = i / HERO_GRID_COLS;

    float cardX = startX + col * (HOME_HERO_CARD_W + HERO_GRID_GAP);
    float cardY = y + row * (HOME_HERO_CARD_H + HERO_GRID_GAP);

    bool isLocked = hero.locked;
    bool isSelected = (i == selectedIndex);
    bool isDragged = (i == draggedIndex);

    // Card background
    Color bgColor = isDragged ? Fade(Colors::DarkBg, 0.5f) : Colors::DarkBg;
    DrawRectangleRec({cardX, cardY, HOME_HERO_CARD_W, HOME_HERO_CARD_H}, bgColor);

    // Hero sprite from cards.png
    if (res.hasTex(std::string(TexKeys::Cards))) {
      const Texture2D& cardsTex = res.tex(std::string(TexKeys::Cards));
      Rectangle srcRect = {
        static_cast<float>(hero.spriteX),
        static_cast<float>(hero.spriteY),
        static_cast<float>(CARD_WIDTH),
        static_cast<float>(CARD_HEIGHT)
      };

      float spriteW = HOME_HERO_CARD_W - HERO_ART_MARGIN * 2;
      float spriteH = HOME_HERO_CARD_H - HERO_ART_MARGIN * 2;
      float spriteX = cardX + HERO_ART_MARGIN;
      float spriteY = cardY + HERO_ART_MARGIN;

      Rectangle dstRect = {spriteX, spriteY, spriteW, spriteH};
      Color tint = isDragged ? Fade(WHITE, 0.4f) : WHITE;
      DrawTexturePro(cardsTex, srcRect, dstRect, {0, 0}, 0.0f, tint);
    }

    // Hero-frame overlay
    if (res.hasTex(std::string(TexKeys::HeroFrame))) {
      const Texture2D& frameTex = res.tex(std::string(TexKeys::HeroFrame));
      Rectangle srcRect = {
        0, 0, static_cast<float>(frameTex.width), static_cast<float>(frameTex.height)
      };
      Rectangle dstRect = {cardX, cardY, HOME_HERO_CARD_W, HOME_HERO_CARD_H};
      Color tint = isDragged ? Fade(WHITE, 0.4f) : WHITE;
      DrawTexturePro(frameTex, srcRect, dstRect, {0, 0}, 0.0f, tint);
    }

    // Hero name at bottom
    Vector2 nameSize = measureText(res, TextStyle::Label, hero.name.c_str());
    float nameX = cardX + (HOME_HERO_CARD_W - nameSize.x) / 2.0f;
    float nameY = cardY + HOME_HERO_CARD_H - 18.0f;
    drawTextOutlined(res, TextStyle::Label, hero.name.c_str(), nameX, nameY, WHITE, BLACK, 1.0f);

    // Locked overlay
    if (isLocked) {
      DrawRectangleRec({cardX, cardY, HOME_HERO_CARD_W, HOME_HERO_CARD_H}, Colors::UnlockOverlay);

      // Lock copy centered
      const char* lockText = "LOCKED";
      Vector2 lockSize = measureText(res, TextStyle::Label, lockText);
      float lockX = cardX + (HOME_HERO_CARD_W - lockSize.x) / 2.0f;
      float lockY = cardY + (HOME_HERO_CARD_H - lockSize.y) / 2.0f - 10.0f;
      drawTextOutlined(res, TextStyle::Label, lockText, lockX, lockY, WHITE, BLACK, 1.0f);

      // Cost text below lock copy
      char costText[32];
      snprintf(costText, sizeof(costText), "%d G", hero.cost);
      Vector2 costSize = measureText(res, TextStyle::Label, costText);
      float costX = cardX + (HOME_HERO_CARD_W - costSize.x) / 2.0f;
      float costY = lockY + 16.0f;
      drawTextOutlined(
        res, TextStyle::Label, costText, costX, costY, Colors::BodyGold, BLACK, 1.0f
      );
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

void drawStartButton(const ResourceManager& res, const Button& btn) {
  Color bg = btn.hovered ? Colors::BodyGold : Colors::ButtonGold;
  DrawRectangleRec(btn.bounds, bg);

  Vector2 textSize = measureText(res, TextStyle::Heading, btn.text.c_str());
  float textX = btn.bounds.x + (btn.bounds.width - textSize.x) / 2.0f;
  float textY = btn.bounds.y + (btn.bounds.height - textSize.y) / 2.0f;
  drawText(res, TextStyle::Heading, btn.text.c_str(), textX, textY, Colors::ButtonText);
}

void drawGoldDisplay(const ResourceManager& res, int gold) {
  char goldText[32];
  snprintf(goldText, sizeof(goldText), "%d G", gold);
  Vector2 size = measureText(res, TextStyle::Body, goldText);
  float x = static_cast<float>(DESIGN_WIDTH) - size.x - 16.0f;
  float y = 16.0f;
  drawText(res, TextStyle::Body, goldText, x, y, Colors::BodyGold);
}

void drawDraggedHero(const ResourceManager& res, const Hero& hero, Vector2 position) {
  float scale = HERO_DRAG_SCALE;
  float cardW = HOME_HERO_CARD_W;
  float cardH = HOME_HERO_CARD_H;
  float drawW = cardW * scale;
  float drawH = cardH * scale;
  float drawX = position.x - drawW / 2.0f;
  float drawY = position.y - drawH / 2.0f;

  // Drop shadow
  DrawRectangleRec({drawX + 8.0f, drawY + 8.0f, drawW, drawH}, Fade(BLACK, 0.3f));

  // Card background
  DrawRectangleRec({drawX, drawY, drawW, drawH}, Colors::CardFront);

  // Hero sprite from cards.png
  if (res.hasTex(std::string(TexKeys::Cards))) {
    const Texture2D& cardsTex = res.tex(std::string(TexKeys::Cards));
    Rectangle srcRect = {
      static_cast<float>(hero.spriteX),
      static_cast<float>(hero.spriteY),
      static_cast<float>(CARD_WIDTH),
      static_cast<float>(CARD_HEIGHT)
    };

    float margin = HERO_ART_MARGIN;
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
    DrawTexturePro(cardsTex, srcRect, dstRect, {0, 0}, 0.0f, WHITE);
  }

  // Hero-frame overlay
  if (res.hasTex(std::string(TexKeys::HeroFrame))) {
    const Texture2D& frameTex = res.tex(std::string(TexKeys::HeroFrame));
    Rectangle srcRect = {
      0, 0, static_cast<float>(frameTex.width), static_cast<float>(frameTex.height)
    };
    Rectangle dstRect = {drawX, drawY, drawW, drawH};
    DrawTexturePro(frameTex, srcRect, dstRect, {0, 0}, 0.0f, WHITE);
  }
}

} // namespace game::render
