// src/core/constants.h — immutable game-wide compile-time constants
#pragma once

#include <string_view>

namespace game {

// Display
constexpr int DESIGN_WIDTH = 960;
constexpr int DESIGN_HEIGHT = 540;
constexpr int INITIAL_WINDOW_WIDTH = 1280;
constexpr int INITIAL_WINDOW_HEIGHT = 720;
constexpr int TARGET_FPS = 60;

// Board layout (virtual pixels)
// CARD_WIDTH/HEIGHT are the sprite-atlas source rects; board faces are scaled.
constexpr int CARD_WIDTH = 80;
constexpr int CARD_HEIGHT = 112;
constexpr int ROW_HEIGHT = 120;
constexpr int SLOTS_PER_ROW = 3;

// Web-style presentation: current row at the bottom, future rows above.
constexpr int BOARD_CARD_WIDTH = 128;
constexpr int BOARD_CARD_HEIGHT = 168;
constexpr int BOARD_CARD_GAP = 8;
constexpr int BOARD_ROW_HEIGHT = 180;
constexpr int BOARD_HERO_GAP = 8;
constexpr int BOARD_HERO_TOP = DESIGN_HEIGHT - BOARD_CARD_HEIGHT - BOARD_HERO_GAP;
constexpr int BOARD_ACTIVE_ROW_Y = BOARD_HERO_TOP - BOARD_ROW_HEIGHT;

// Right-hand map column (virtual pixels)
constexpr float MAP_X = 732.0f;
constexpr float MAP_WIDTH = 220.0f;
constexpr float CARD_ROUNDNESS = 0.08f;
constexpr int CARD_SEGMENTS = 4;

// Hero grid layout — home screen (virtual pixels)
constexpr float HOME_HERO_CARD_W = 128.0f;
constexpr float HOME_HERO_CARD_H = 168.0f;
constexpr float HERO_GRID_GAP = 16.0f;
constexpr int HERO_GRID_COLS = 4;
constexpr int HERO_GRID_ROWS = 2;

// Drop card (virtual pixels)
constexpr float DROP_CARD_W = 144.0f;
constexpr float DROP_CARD_H = 184.0f;

// Menu bar
constexpr float MENU_BAR_H = 40.0f;

// Home screen title (matches the web reference layout)
constexpr float HOME_TITLE_Y = MENU_BAR_H + 4.0f;

// Hero grid layout — in-game hero panel (virtual pixels)
constexpr float HERO_CARD_W = 80.0f;
constexpr float HERO_CARD_H = 112.0f;
constexpr float HERO_GRID_Y = 120.0f;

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
