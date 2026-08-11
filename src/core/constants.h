// src/core/constants.h — immutable game-wide compile-time constants
#pragma once

namespace game {

// Display
constexpr int DESIGN_WIDTH = 960;
constexpr int DESIGN_HEIGHT = 540;
constexpr int INITIAL_WINDOW_WIDTH = 1280;
constexpr int INITIAL_WINDOW_HEIGHT = 720;
constexpr int TARGET_FPS = 60;

// Board layout (virtual pixels)
constexpr int CARD_WIDTH = 80;
constexpr int CARD_HEIGHT = 112;
constexpr int ROW_HEIGHT = 120;
constexpr int SLOTS_PER_ROW = 3;

// Hero grid layout — home screen (virtual pixels)
constexpr float HOME_HERO_CARD_W = 128.0f;
constexpr float HOME_HERO_CARD_H = 168.0f;
constexpr float HERO_GRID_GAP = 12.0f;
constexpr int HERO_GRID_COLS = 4;
constexpr int HERO_GRID_ROWS = 2;

// Drop card (virtual pixels)
constexpr float DROP_CARD_W = 144.0f;
constexpr float DROP_CARD_H = 184.0f;

// Menu bar
constexpr float MENU_BAR_H = 40.0f;

// Hero grid layout — in-game hero panel (virtual pixels)
constexpr float HERO_CARD_W = 80.0f;
constexpr float HERO_CARD_H = 112.0f;
constexpr float HERO_GRID_Y = 120.0f;

// Hero drag-and-drop
constexpr float HERO_DRAG_SCALE = 1.25f;

} // namespace game
