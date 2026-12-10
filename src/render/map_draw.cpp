// src/render/map_draw.cpp — Right-hand map rail (web parity, T042)
//
// One equal-height segment per board row over the full rail height, row 0
// at the bottom. Segment line is grey #666355, gold for the active row and
// the next two (web .incoming), and the whole row fades to 25% once past.
// Icons follow the web rules: item (star, any item slot), monsters (skull
// only when every placed slot is a non-boss monster), boss (red skull),
// biome, place (chest) — in that order, at most one of each. Consumed
// slots count as empty, matching the web's cleared slots. The portrait
// rail (50px) fits two 14px icons per row; generated boards produce at
// most two icon types per row. No row numbers (the web has none).

#include "render/map_draw.h"

#include "core/colors.h"
#include "core/res_keys.h"
#include "core/slugs.h"
#include "core/sprite_rects.h"
#include "raylib.h"

#include <vector>

namespace game::render {

using namespace game;

namespace {

constexpr float MAP_LINE_WIDTH = 4.0f;
constexpr float MAP_LINE_OFFSET = 8.0f;
constexpr float MAP_ICON_SIZE = 14.0f;
constexpr float MAP_ICON_GAP = 4.0f;
constexpr float MAP_ICON_X = 17.0f;
constexpr int MAP_MAX_ICONS = 2;
constexpr Color MAP_LINE_COLOR = {102, 99, 85, 255}; // web #666355

// Icons for one row, in web DOM order. Consumed slots are empty (the web
// clears a slot's card once played), and unplaced slots are skipped.
std::vector<Rectangle> rowIcons(const std::vector<CardSlot>& row) {
  bool hasItem = false;
  bool hasBoss = false;
  bool hasBiome = false;
  bool hasPlace = false;
  int placedCount = 0;
  int monsterCount = 0;
  for (const CardSlot& slot : row) {
    if (slot.consumed || isEmptySlot(slot)) {
      continue;
    }
    ++placedCount;
    const Card& card = slot.card;
    switch (card.cardType) {
    case CardType::Item:
      hasItem = true;
      break;
    case CardType::Monster:
      if (card.slug == Cards::Boss) {
        hasBoss = true;
      } else {
        ++monsterCount;
      }
      break;
    case CardType::Biome:
      hasBiome = true;
      break;
    case CardType::Place:
      hasPlace = true;
      break;
    default:
      break;
    }
  }

  std::vector<Rectangle> icons;
  if (hasItem) {
    icons.push_back(SpriteRects::Icons::Star);
  }
  if (placedCount > 0 && monsterCount == placedCount) {
    icons.push_back(SpriteRects::Icons::Skull);
  }
  if (hasBoss) {
    icons.push_back(SpriteRects::Icons::SkullRed);
  }
  if (hasBiome) {
    icons.push_back(SpriteRects::Icons::Biome);
  }
  if (hasPlace) {
    icons.push_back(SpriteRects::Icons::Place);
  }
  return icons;
}

} // anonymous namespace

void drawMap(
  const ResourceManager& res,
  const std::vector<std::vector<CardSlot>>& board,
  int currentRow,
  float x,
  float y,
  float width,
  float height
) {
  (void)width;
  const int rowCount = static_cast<int>(board.size());
  if (rowCount <= 0 || height <= 0.0f) {
    return;
  }

  const float segH = height / static_cast<float>(rowCount);
  const float lineX = x + MAP_LINE_OFFSET;
  const bool hasIcons = res.hasTex(std::string(TexKeys::Icons));
  const Texture2D& iconsTex = hasIcons ? res.tex(std::string(TexKeys::Icons)) : Texture2D{};

  for (int row = 0; row < rowCount; ++row) {
    // Row 0 at the bottom (web column-reverse).
    float segY = y + height - static_cast<float>(row + 1) * segH;
    bool isPast = row < currentRow;
    bool isLit = row == currentRow || (row > currentRow && row < currentRow + 3);
    float alpha = isPast ? 0.25f : 1.0f;

    Color lineColor = isLit ? Colors::BodyGold : MAP_LINE_COLOR;
    DrawRectangleRec({lineX, segY, MAP_LINE_WIDTH, segH}, Fade(lineColor, alpha));
    // Web line border-top/bottom: 1px dark separators at both edges.
    DrawRectangleRec({lineX, segY, MAP_LINE_WIDTH, 1.0f}, Fade(Colors::ButtonText, alpha));
    DrawRectangleRec(
      {lineX, segY + segH - 1.0f, MAP_LINE_WIDTH, 1.0f}, Fade(Colors::ButtonText, alpha)
    );

    if (hasIcons) {
      std::vector<Rectangle> rowIconRects = rowIcons(board[row]);
      float iconY = segY + segH / 2.0f - MAP_ICON_SIZE / 2.0f;
      int drawn = 0;
      for (Rectangle src : rowIconRects) {
        if (drawn >= MAP_MAX_ICONS) {
          break;
        }
        float iconX = x + MAP_ICON_X + static_cast<float>(drawn) * (MAP_ICON_SIZE + MAP_ICON_GAP);
        DrawTexturePro(
          iconsTex,
          src,
          {iconX, iconY, MAP_ICON_SIZE, MAP_ICON_SIZE},
          {0, 0},
          0.0f,
          Fade(WHITE, alpha)
        );
        ++drawn;
      }
    }

    // Player triangle at the active segment's bottom edge (web .player).
    if (row == currentRow) {
      float bottomY = segY + segH;
      DrawTriangle({x, bottomY - 6.0f}, {x, bottomY + 6.0f}, {x + 6.0f, bottomY}, Colors::BodyGold);
    }
  }
}

} // namespace game::render
