// src/core/colors.h — Named color constants for UI and rendering
#pragma once

#include "raylib.h"

namespace game::Colors {

// Card type background colors (from specs/game/02-card-types.md)
// T041: these are the web card's right-half tint / frame colours — the card
// body itself is cream (CardFront), not a flat type-colour fill.
inline constexpr Color MonsterBg = {83, 66, 141, 255}; // #53428d
inline constexpr Color HealBg = {217, 71, 67, 255};    // #d94743
inline constexpr Color ShieldBg = {97, 97, 97, 255};   // #616161
inline constexpr Color GoldBg = {210, 185, 149, 255};  // #d2b995 — unified gold (text/glow)
inline constexpr Color GoldTint = {251, 192, 45, 255}; // #fbc02d — gold card tint/frame
inline constexpr Color DarkBg = {30, 30, 40, 255};     // Item/Drop/Biome + card-back
inline constexpr Color PlaceBg = {243, 209, 159, 255}; // #f3d19f
inline constexpr Color EndCardBg = {255, 215, 0, 255}; // gold glow

// UI palette (original web build)
inline constexpr Color MenuBg = {39, 38, 32, 255};            // #272620 — menu bar
inline constexpr Color HomeBg = {43, 42, 36, 255};            // #2b2a24 — home background
inline constexpr Color BodyGold = {210, 185, 149, 255};       // #d2b995 — primary gold
inline constexpr Color ButtonGold = {180, 158, 126, 255};     // #b49e7e — button default
inline constexpr Color ButtonText = {43, 42, 36, 255};        // #2b2a24 — button text
inline constexpr Color CardFront = {244, 227, 203, 255};      // #f4e3cb — card cream
inline constexpr Color HeartRed = {235, 70, 70, 255};         // HP heart on cream cards
inline constexpr Color UnlockOverlay = {43, 42, 36, 191};     // rgba(43,42,36,0.75)
inline constexpr Color DescriptionText = {129, 112, 86, 255}; // #817056
inline constexpr Color CardText = {43, 42, 36, 255};          // #2b2a24 — web card name/value ink
inline constexpr Color SmallStatGray = {157, 154, 138, 255};  // #9d9a8a — hero "/max" suffix
inline constexpr Color DefeatRed = {200, 60, 60, 255};        // #c83c3c — defeat title
inline constexpr Color DropHighlight = {232, 143, 40, 255};   // #e88f28 — drop target overlay

} // namespace game::Colors
