// src/core/sprite_rects.h — Named sprite source rects for sprite sheets
#pragma once

#include "raylib.h"

namespace game::SpriteRects {

// icons.png — 80x32, 4 columns × 2 rows, 16x16 each
// FIX: icon naming
namespace Icons {
constexpr Rectangle Star = {0.0f, 0.0f, 16.0f, 16.0f};
constexpr Rectangle Skull = {16.0f, 0.0f, 16.0f, 16.0f};
constexpr Rectangle SkullRed = {32.0f, 0.0f, 16.0f, 16.0f};
constexpr Rectangle Heart = {48.0f, 0.0f, 16.0f, 16.0f};
constexpr Rectangle ArrowUp = {0.0f, 16.0f, 16.0f, 16.0f};
constexpr Rectangle ArrowDown = {16.0f, 16.0f, 16.0f, 16.0f};
constexpr Rectangle Sword = {32.0f, 16.0f, 16.0f, 16.0f};
constexpr Rectangle Boot = {48.0f, 16.0f, 16.0f, 16.0f};
// Web map icons (icons.png): biome at (32,16), place at (48,16).
constexpr Rectangle Biome = {32.0f, 16.0f, 16.0f, 16.0f};
constexpr Rectangle Place = {48.0f, 16.0f, 16.0f, 16.0f};
} // namespace Icons

} // namespace game::SpriteRects
