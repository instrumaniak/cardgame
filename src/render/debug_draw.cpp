// src/render/debug_draw.cpp — Game-space debug outlines (drawing only)
#include "render/debug_draw.h"

#include "core/constants.h"
#include "logic/fog.h"
#include "logic/trace.h"
#include "raylib.h"

#include <algorithm>
#include <vector>

namespace game::render {

namespace {

Color typeColor(CardType type) {
  switch (type) {
  case CardType::Monster:
    return PURPLE;
  case CardType::Heal:
    return RED;
  case CardType::Shield:
    return GRAY;
  case CardType::Gold:
    return GOLD;
  case CardType::Item:
  case CardType::Drop:
    return SKYBLUE;
  case CardType::Place:
    return ORANGE;
  case CardType::Biome:
    return GREEN;
  case CardType::EndCard:
    return YELLOW;
  }
  return WHITE;
}

} // anonymous namespace

void drawDebugBoard(const GameState& state, const DebugAnimationInfo& anim, float x, float y) {
  const float slotW = static_cast<float>(BOARD_CARD_WIDTH);
  const float slotH = static_cast<float>(BOARD_CARD_HEIGHT);
  std::vector<int> legal = logic::legalColumns(state);

  int totalRows = static_cast<int>(state.board.size());
  for (int row = 0; row < totalRows; ++row) {
    if (!logic::rowVisible(row, state.currentRow)) {
      continue;
    }
    float rowY =
      y - static_cast<float>(row - state.currentRow) * static_cast<float>(BOARD_ROW_HEIGHT);
    for (int col = 0; col < 3 && col < static_cast<int>(state.board[row].size()); ++col) {
      const CardSlot& slot = state.board[row][col];
      float cardX = x + col * (slotW + BOARD_CARD_GAP);
      Rectangle rect = {cardX, rowY, slotW, slotH};

      Color color = Fade(GRAY, 0.35f);
      if (slot.placed && slot.consumed) {
        color = Fade(DARKGRAY, 0.9f);
      } else if (slot.placed) {
        color = typeColor(slot.card.cardType);
      }
      DrawRectangleLinesEx(rect, 3.0f, color);

      bool isLegal =
        (row == state.currentRow && std::find(legal.begin(), legal.end(), col) != legal.end());
      if (isLegal) {
        DrawRectangleLinesEx({cardX + 6, rowY + 6, slotW - 12, slotH - 12}, 3.0f, GREEN);
      }
      if (anim.hoveredCol == col && row == state.currentRow) {
        Color hoverColor = anim.hoverValid ? LIME : RED;
        DrawRectangleLinesEx({cardX + 12, rowY + 12, slotW - 24, slotH - 24}, 3.0f, hoverColor);
      }
    }
  }
}

} // namespace game::render
