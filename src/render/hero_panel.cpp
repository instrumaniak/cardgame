// src/render/hero_panel.cpp — Inventory icon strip (portrait bottom strip, T040)
#include "render/hero_panel.h"

#include "core/colors.h"
#include "core/res_keys.h"
#include "core/typography.h"
#include "raylib.h"

#include <algorithm>

namespace game::render {

using namespace game;

namespace {

constexpr float ICON_BOX = 34.0f;
constexpr float ICON_GAP = 6.0f;
constexpr int MAX_VISIBLE_ITEMS = 4;

} // namespace

void drawInventoryIcons(
  const ResourceManager& res, const std::vector<Card>& items, float x, float y
) {
  const bool hasCards = res.hasTex(std::string(TexKeys::Cards));
  const Texture2D& cardsTex = hasCards ? res.tex(std::string(TexKeys::Cards)) : Texture2D{};

  float cursorX = x;
  int shown = 0;
  for (const Card& item : items) {
    if (shown >= MAX_VISIBLE_ITEMS) {
      break;
    }
    DrawRectangleRec({cursorX, y, ICON_BOX, ICON_BOX}, Colors::DarkBg);

    if (hasCards && item.spriteW > 0 && item.spriteH > 0) {
      float scale = std::min(
        ICON_BOX / static_cast<float>(item.spriteW), ICON_BOX / static_cast<float>(item.spriteH)
      );
      float spriteW = static_cast<float>(item.spriteW) * scale;
      float spriteH = static_cast<float>(item.spriteH) * scale;
      float spriteX = cursorX + (ICON_BOX - spriteW) / 2.0f;
      float spriteY = y + (ICON_BOX - spriteH) / 2.0f;
      Rectangle src = {
        static_cast<float>(item.spriteX),
        static_cast<float>(item.spriteY),
        static_cast<float>(item.spriteW),
        static_cast<float>(item.spriteH)
      };
      DrawTexturePro(cardsTex, src, {spriteX, spriteY, spriteW, spriteH}, {0, 0}, 0.0f, WHITE);
    }

    cursorX += ICON_BOX + ICON_GAP;
    ++shown;
  }

  // Overflow badge so items past the cap are not silently hidden (T040 gate).
  int total = static_cast<int>(items.size());
  if (total > MAX_VISIBLE_ITEMS) {
    char badge[16];
    snprintf(badge, sizeof(badge), "+%d", total - MAX_VISIBLE_ITEMS);
    drawTextOutlined(res, TextStyle::Label, badge, cursorX + 2.0f, y + 10.0f, WHITE, BLACK, 1.0f);
  }
}

} // namespace game::render
