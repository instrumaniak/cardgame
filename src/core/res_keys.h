// src/core/res_keys.h — ResourceManager asset key constants
#pragma once

#include <string_view>

namespace game::TexKeys {
inline constexpr std::string_view Cards = "cards";
inline constexpr std::string_view CardBack = "card-back";
inline constexpr std::string_view CardFramePurple = "card-frame-purple";
inline constexpr std::string_view CardFrameRed = "card-frame-red";
inline constexpr std::string_view CardFrameGray = "card-frame-gray";
inline constexpr std::string_view CardFrameYellow = "card-frame-yellow";
inline constexpr std::string_view HeroFrame = "hero-frame";
inline constexpr std::string_view ChestFrame = "chest-frame";
inline constexpr std::string_view LightFrame = "light-frame";
inline constexpr std::string_view CardBgDecoDark = "card-bg-deco-no-value-dark";
inline constexpr std::string_view CardBgDeco = "card-bg-deco";
inline constexpr std::string_view CardBgDecoNoValue = "card-bg-deco-no-value";
inline constexpr std::string_view BiomeFrame = "biome-frame";
inline constexpr std::string_view ShieldStat = "shield-stat";
inline constexpr std::string_view Icons = "icons";
inline constexpr std::string_view Hit = "hit";       // T044 blood strip
inline constexpr std::string_view Shards = "shards"; // T044 shield-cross strip
inline constexpr std::string_view Bubble = "bubble"; // T044 monster bubble
} // namespace game::TexKeys

namespace game::FntKeys {
inline constexpr std::string_view AlegreyaRegular = "Alegreya-Regular";
inline constexpr std::string_view AlegreyaBold = "Alegreya-Bold";
} // namespace game::FntKeys
