// src/render/board_draw.cpp — Board grid drawing with fog behavior

#include "render/board_draw.h"

#include "core/colors.h"
#include "core/constants.h"
#include "logic/fog.h"
#include "logic/items.h"
#include "raylib.h"
#include "render/card_draw.h"

namespace game::render {

using namespace game;

void drawBoard(
  const ResourceManager& res,
  const std::vector<std::vector<CardSlot>>& board,
  int currentRow,
  float x,
  float y,
  const std::vector<Card>& items,
  int hoveredCol,
  bool hoverValid,
  bool revealHidden
) {
  int nbRowsHidden = logic::getNbRowsHidden(items);
  int totalRows = static_cast<int>(board.size());
  float slotW = static_cast<float>(BOARD_CARD_WIDTH);
  float slotH = static_cast<float>(BOARD_CARD_HEIGHT);

  for (int row = 0; row < totalRows; ++row) {
    if (!logic::rowVisible(row, currentRow)) {
      continue;
    }

    bool fogged = logic::rowFog(row, currentRow, nbRowsHidden) && !revealHidden;
    bool isActive = (row == currentRow);
    // Web-style layout: current row is lowest, future rows stack above it.
    float rowY = y - static_cast<float>(row - currentRow) * static_cast<float>(BOARD_ROW_HEIGHT);

    // The web reference has no row-wide highlight band; only hovered slots glow.
    int cols = static_cast<int>(board[row].size());
    for (int col = 0; col < cols; ++col) {
      const CardSlot& slot = board[row][col];
      float cardX = x + col * (slotW + BOARD_CARD_GAP);

      if (isEmptySlot(slot)) {
        continue;
      }

      if (slot.consumed) {
        DrawRectangleRec({cardX, rowY, slotW, slotH}, Fade(Colors::DarkBg, 0.5f));
      } else {
        drawCard(res, slot.card, cardX, rowY, slotW, slotH, !fogged, items);
      }

      // Orange drop highlight on hovered slot
      if (isActive && col == hoveredCol && hoverValid && !slot.consumed) {
        DrawRectangleRec({cardX, rowY, slotW, slotH}, Fade(Colors::DropHighlight, 0.25f));
      }
    }
  }
}

} // namespace game::render
