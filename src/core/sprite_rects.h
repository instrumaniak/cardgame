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

// cards.png 32x32 icon rects for place/biome/end cards (T041). These slugs
// have no items.json/cards.json entries in the web data either; the web CSS
// (.card-<slug> .illustration .img) pins each rect. Plain ints (not raylib
// Rectangle) so the data layer can consume them during enrichment.
struct RectI {
  int x, y, w, h;
};

namespace Cards {
inline constexpr RectI Chest = {1504, 554, 32, 32};
inline constexpr RectI GoldenChest = {1633, 567, 32, 32};
inline constexpr RectI Forest = {1585, 519, 32, 32};
inline constexpr RectI Desert = {1504, 650, 32, 32};
inline constexpr RectI Cave = {1504, 506, 32, 32};
inline constexpr RectI EnchantedLands = {1585, 471, 32, 32};
inline constexpr RectI Abyss = {1504, 218, 32, 32};
inline constexpr RectI Underworld = {1633, 1431, 32, 32};
inline constexpr RectI End = {1633, 471, 32, 32};
} // namespace Cards

} // namespace game::SpriteRects
