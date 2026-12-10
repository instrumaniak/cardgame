// src/render/board_draw.cpp — Board grid drawing with fog behavior

#include "render/board_draw.h"

#include "anim/easing.h"
#include "core/colors.h"
#include "core/constants.h"
#include "logic/fog.h"
#include "logic/items.h"
#include "raylib.h"
#include "render/card_draw.h"

#include <algorithm>

namespace game::render {

using namespace game;

namespace {

// Web draw-enter stagger (T044): transition-delay by (visible row,
// column) — row 0: 0/.10/.15, row 1: .20/.25/.30, row 2: .35/.40/.45.
constexpr float DEAL_DELAYS[3][3] = {
  {0.0f, 0.10f, 0.15f}, {0.20f, 0.25f, 0.30f}, {0.35f, 0.40f, 0.45f}
};
constexpr float DEAL_DURATION = 1.0f;
// Web cards enter from translateY(-1000px) on a 168px-tall card.
constexpr float DEAL_TRAVEL = 1000.0f * (static_cast<float>(BOARD_CARD_HEIGHT) / 168.0f);

} // namespace

void drawBoard(
  const ResourceManager& res,
  const std::vector<std::vector<CardSlot>>& board,
  int currentRow,
  float x,
  float y,
  const std::vector<Card>& items,
  int hoveredCol,
  bool hoverValid,
  bool revealHidden,
  float rowOffsetY,
  float dealTime,
  float scrollProgress
) {
  int nbRowsHidden = logic::getNbRowsHidden(items);
  int totalRows = static_cast<int>(board.size());
  float slotW = static_cast<float>(BOARD_CARD_WIDTH);
  float slotH = static_cast<float>(BOARD_CARD_HEIGHT);

  // Row scroll (T045): web commits the new row index immediately, so
  // fog flips at scroll start (evaluated against the incoming row),
  // the outgoing row fades out and the entering top row fades in
  // over the same 0.5s transition as the slide.
  bool scrolling = scrollProgress >= 0.0f;
  float scrollEase = scrolling ? anim::easeOutQuart(std::clamp(scrollProgress, 0.0f, 1.0f)) : 0.0f;
  // Web rows also fade in on mount (opacity transition 0.5s) under
  // the per-card draw-enter cascade.
  float dealRowOpacity =
    dealTime >= 0.0f ? anim::easeOutQuart(std::clamp(dealTime / 0.5f, 0.0f, 1.0f)) : 1.0f;

  for (int row = 0; row < totalRows; ++row) {
    bool enteringRow = scrolling && row == currentRow + 3;
    if (!logic::rowVisible(row, currentRow) && !enteringRow) {
      continue;
    }

    int fogRef = (scrolling && row > currentRow) ? currentRow + 1 : currentRow;
    bool fogged = logic::rowFog(row, fogRef, nbRowsHidden) && !revealHidden;

    float rowOpacity = dealRowOpacity;
    if (scrolling) {
      if (row == currentRow) {
        rowOpacity *= 1.0f - scrollEase;
      } else if (enteringRow) {
        rowOpacity *= scrollEase;
      }
    }
    bool isActive = (row == currentRow);
    // Web-style layout: current row is lowest, future rows stack above it.
    float rowY =
      y - static_cast<float>(row - currentRow) * static_cast<float>(BOARD_ROW_HEIGHT) + rowOffsetY;

    int visibleRow = row - currentRow;
    if (visibleRow < 0) {
      visibleRow = 0;
    } else if (visibleRow > 2) {
      visibleRow = 2;
    }

    // The web reference has no row-wide highlight band; only hovered slots glow.
    int cols = static_cast<int>(board[row].size());
    for (int col = 0; col < cols; ++col) {
      const CardSlot& slot = board[row][col];
      float cardX = x + col * (slotW + BOARD_CARD_GAP);
      float cardY = rowY;

      if (isEmptySlot(slot)) {
        continue;
      }

      // Deal-in cascade (T044): cards enter from above with opacity,
      // staggered by visible row/column like the web draw transition.
      float dealOpacity = 1.0f;
      if (dealTime >= 0.0f) {
        float delay = DEAL_DELAYS[visibleRow][col < 3 ? col : 2];
        float t = std::clamp((dealTime - delay) / DEAL_DURATION, 0.0f, 1.0f);
        float eased = anim::easeOutQuart(t);
        cardY = rowY - (1.0f - eased) * DEAL_TRAVEL;
        dealOpacity = eased;
      }

      float cardOpacity = dealOpacity * rowOpacity;
      if (slot.consumed) {
        DrawRectangleRec({cardX, cardY, slotW, slotH}, Fade(Colors::DarkBg, 0.5f * cardOpacity));
      } else if (fogged) {
        drawCardBack(res, cardX, cardY, slotW, slotH, cardOpacity);
      } else {
        drawCard(res, slot.card, cardX, cardY, slotW, slotH, true, items, cardOpacity);
      }

      // Orange drop highlight on hovered slot
      if (isActive && col == hoveredCol && hoverValid && !slot.consumed) {
        DrawRectangleRec({cardX, cardY, slotW, slotH}, Fade(Colors::DropHighlight, 0.25f));
      }
    }
  }
}

} // namespace game::render
