// src/render/map_draw.cpp — Right-hand map column drawing

#include "render/map_draw.h"

#include "core/colors.h"
#include "core/constants.h"
#include "core/res_keys.h"
#include "core/sprite_rects.h"
#include "core/typography.h"
#include "raylib.h"

#include <cstdio>
#include <optional>

namespace game::render {

using namespace game;

namespace {

constexpr float MAP_LINE_WIDTH = 4.0f;
constexpr float MAP_ICON_SIZE = 16.0f;
constexpr Color MAP_LINE_COLOR = {102, 99, 85, 255};

Rectangle iconFor(CardType type) {
  switch (type) {
  case CardType::Monster:
    return SpriteRects::Icons::Skull;
  case CardType::Biome:
    return SpriteRects::Icons::Biome;
  case CardType::Place:
    return SpriteRects::Icons::Place;
  case CardType::Item:
  case CardType::Drop:
    return SpriteRects::Icons::Star;
  default:
    return SpriteRects::Icons::ArrowUp;
  }
}

std::optional<CardType> dominantType(const std::vector<CardSlot>& row) {
  bool hasMonster = false;
  bool hasBiome = false;
  bool hasPlace = false;
  bool hasItem = false;
  for (const CardSlot& slot : row) {
    if (slot.consumed || isEmptySlot(slot)) {
      continue;
    }
    switch (slot.card.cardType) {
    case CardType::Monster:
      hasMonster = true;
      break;
    case CardType::Biome:
      hasBiome = true;
      break;
    case CardType::Place:
      hasPlace = true;
      break;
    case CardType::Item:
    case CardType::Drop:
      hasItem = true;
      break;
    default:
      break;
    }
  }
  if (hasMonster)
    return CardType::Monster;
  if (hasBiome)
    return CardType::Biome;
  if (hasPlace)
    return CardType::Place;
  if (hasItem)
    return CardType::Item;
  return std::nullopt;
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

  float lineX = x + 8.0f;
  DrawRectangleRec({lineX, y, MAP_LINE_WIDTH, height}, MAP_LINE_COLOR);

  const bool hasIcons = res.hasTex(std::string(TexKeys::Icons));
  const Texture2D& icons = hasIcons ? res.tex(std::string(TexKeys::Icons)) : Texture2D{};

  for (int row = currentRow; row < currentRow + 3; ++row) {
    if (row < 0 || row >= static_cast<int>(board.size())) {
      break;
    }
    float markerY = BOARD_ACTIVE_ROW_Y + BOARD_CARD_HEIGHT / 2.0f -
                    static_cast<float>(row - currentRow) * BOARD_ROW_HEIGHT;
    if (markerY < y || markerY > y + height) {
      continue;
    }

    bool isActive = (row == currentRow);
    DrawRectangleRec(
      {lineX - 4.0f, markerY - 4.0f, MAP_LINE_WIDTH + 8.0f, MAP_LINE_WIDTH + 8.0f},
      isActive ? Colors::BodyGold : MAP_LINE_COLOR
    );

    Rectangle dst = {lineX + 12.0f, markerY - MAP_ICON_SIZE / 2.0f, MAP_ICON_SIZE, MAP_ICON_SIZE};
    if (hasIcons) {
      if (std::optional<CardType> rowType = dominantType(board[row])) {
        Rectangle src = iconFor(*rowType);
        DrawTexturePro(icons, src, dst, {0, 0}, 0.0f, WHITE);
      }
    }

    // Row number below the icon, centered on it — the portrait rail is only
    // ~50px wide, so side-by-side text clips for 2-digit rows (T040).
    char levelText[16];
    snprintf(levelText, sizeof(levelText), "%d", row + 1);
    Vector2 levelSize = measureText(res, TextStyle::Label, levelText);
    float levelX = dst.x + (MAP_ICON_SIZE - levelSize.x) / 2.0f;
    drawText(
      res,
      TextStyle::Label,
      levelText,
      levelX,
      markerY + MAP_ICON_SIZE / 2.0f + 2.0f,
      isActive ? Colors::BodyGold : Colors::DescriptionText
    );
  }

  // Faded markers for already-cleared rows beneath the hero.
  for (int past = 1; past <= 2 && currentRow - past >= 0; ++past) {
    float markerY = BOARD_HERO_TOP + 44.0f + static_cast<float>(past - 1) * 22.0f;
    DrawCircle(lineX + MAP_LINE_WIDTH / 2.0f, markerY, 4.0f, Fade(Colors::BodyGold, 0.3f));
  }
}

} // namespace game::render
