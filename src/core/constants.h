// src/core/constants.h — immutable game-wide compile-time constants
#pragma once

#include <string_view>

namespace game {

// Display (portrait, T040: both desktop and Android share this canvas)
constexpr int DESIGN_WIDTH = 540;
constexpr int DESIGN_HEIGHT = 960;
constexpr int INITIAL_WINDOW_WIDTH = 540;
constexpr int INITIAL_WINDOW_HEIGHT = 960;
constexpr int TARGET_FPS = 60;

// Board layout (virtual pixels)
// CARD_WIDTH/HEIGHT are the sprite-atlas source rects; board faces are scaled.
constexpr int CARD_WIDTH = 80;
constexpr int CARD_HEIGHT = 112;
constexpr int SLOTS_PER_ROW = 3;

// Portrait presentation: current row above the hero, future rows stacked
// above it, and a reserved strip below the hero for inventory icons.
constexpr int BOARD_CARD_WIDTH = 148;
constexpr int BOARD_CARD_HEIGHT = 194;
constexpr int BOARD_CARD_GAP = 8;
constexpr int BOARD_ROW_HEIGHT = 210;
constexpr int BOARD_BOTTOM_STRIP = 56;
constexpr float BOARD_X = 24.0f;
constexpr int BOARD_HERO_TOP = DESIGN_HEIGHT - BOARD_CARD_HEIGHT - BOARD_BOTTOM_STRIP;
constexpr int BOARD_ACTIVE_ROW_Y = BOARD_HERO_TOP - BOARD_ROW_HEIGHT;

// Right-hand map rail (virtual pixels)
constexpr float MAP_X = 490.0f;
constexpr float MAP_WIDTH = 50.0f;
constexpr float CARD_ROUNDNESS = 0.08f;
constexpr int CARD_SEGMENTS = 4;

// Hero grid layout — home screen (virtual pixels, 2x2 = 4 account heroes)
constexpr float HOME_HERO_CARD_W = 160.0f;
constexpr float HOME_HERO_CARD_H = 210.0f;
constexpr float HERO_GRID_GAP = 16.0f;
constexpr int HERO_GRID_COLS = 2;
constexpr int HERO_GRID_ROWS = 2;
constexpr float HOME_GRID_X =
  (DESIGN_WIDTH - (HERO_GRID_COLS * HOME_HERO_CARD_W + (HERO_GRID_COLS - 1) * HERO_GRID_GAP)) /
  2.0f;

// Drop card (virtual pixels)
constexpr float DROP_CARD_W = 144.0f;
constexpr float DROP_CARD_H = 184.0f;

// Menu bar
constexpr float MENU_BAR_H = 40.0f;

// Home screen title (matches the web reference layout)
constexpr float HOME_TITLE_Y = MENU_BAR_H + 4.0f;

// Home screen drop card + hero grid origins (single source for draw + hit-tests)
constexpr float HOME_DROP_Y = MENU_BAR_H + 60.0f;
constexpr float HOME_GRID_Y = HOME_DROP_Y + DROP_CARD_H + 16.0f;

// Hero drag-and-drop
constexpr float HERO_DRAG_SCALE = 1.25f;

// Hero sprite offsets within card (percentage of card dimensions)
// These match the original game's per-hero CSS transforms
struct HeroSpriteOffset {
  float xPct;  // horizontal offset as fraction of card width
  float yPct;  // vertical offset as fraction of card height
  float scale; // sprite scale factor
};

// Default offset for heroes without specific positioning
constexpr HeroSpriteOffset HERO_SPRITE_DEFAULT = {0.0f, 0.0f, 1.0f};

// Per-hero sprite offsets (slug -> offset)
constexpr int HERO_SPRITE_OFFSET_COUNT = 8;
struct HeroSpriteEntry {
  std::string_view slug;
  HeroSpriteOffset offset;
};

constexpr HeroSpriteEntry HERO_SPRITE_OFFSETS[HERO_SPRITE_OFFSET_COUNT] = {
  {"headless-knight", {-0.05f, -0.15f, 1.0f}},
  {"thief", {-0.15f, -0.10f, 1.0f}},
  {"harpy", {-0.15f, -0.10f, 1.0f}},
  {"warrior", {-0.20f, -0.12f, 1.0f}},
  {"dark-knight", {-0.30f, -0.22f, 1.0f}},
  {"mage", {-0.25f, -0.18f, 1.0f}},
  {"spirit", {-0.28f, -0.22f, 1.0f}},
  {"anubis", {-0.28f, -0.15f, 1.0f}},
};

} // namespace game
