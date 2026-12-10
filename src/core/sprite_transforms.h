// src/core/sprite_transforms.h — Web CSS illustration transforms (T041)
//
// Transcribed from the offline web build's compiled CSS
// (.hero.card-<slug> / .card.monster.card-<biome>-<slug> illustration rules).
// Semantics mirror the CSS: the .img box sits at left:50%/top:50% (its
// corner at the illustration centre), then translate() shifts it by a
// fraction of its own (unscaled) size, scale() sizes it, and scaleX(-1)
// mirrors it. Render code converts these to a destination rect at the
// card's scale factor (centre offset = (0.5 + translate) * sprite size).
#pragma once

#include <string_view>

namespace game {

struct IllustrationTransform {
  float translateXPct; // fraction of sprite width (CSS translate X%)
  float translateYPct; // fraction of sprite height (CSS translate Y%)
  float scale;         // CSS scale() multiplier on sprite size
  bool flipX;          // CSS scaleX(-1)
};

// Defaults from the web base rules: heroes/monsters scale(1) centred;
// 32px icons scale(2) centred.
inline constexpr IllustrationTransform ILLUSTRATION_DEFAULT_HERO = {-0.5f, -0.5f, 1.0f, false};
inline constexpr IllustrationTransform ILLUSTRATION_DEFAULT_MONSTER = {-0.5f, -0.5f, 1.0f, false};
inline constexpr IllustrationTransform ILLUSTRATION_DEFAULT_ICON = {-0.5f, -0.5f, 2.0f, false};

struct HeroIllustrationEntry {
  std::string_view slug;
  IllustrationTransform transform;
};

inline constexpr HeroIllustrationEntry HERO_ILLUSTRATION_TRANSFORMS[] = {
  {"headless-knight", {-0.05f, -0.25f, 1.5f, true}},
  {"thief", {-0.3f, -0.25f, 1.5f, true}},
  {"harpy", {-0.3f, -0.2f, 1.5f, true}},
  {"warrior", {-0.4f, -0.25f, 1.25f, true}},
  {"dark-knight", {-0.6f, -0.45f, 1.5f, true}},
  {"mage", {-0.5f, -0.37f, 1.25f, true}},
  {"spirit", {-0.55f, -0.45f, 1.25f, true}},
  {"anubis", {-0.55f, -0.3f, 1.5f, true}},
};

inline IllustrationTransform heroIllustrationTransform(std::string_view slug) {
  for (const auto& entry : HERO_ILLUSTRATION_TRANSFORMS) {
    if (entry.slug == slug) {
      return entry.transform;
    }
  }
  return ILLUSTRATION_DEFAULT_HERO;
}

struct MonsterIllustrationEntry {
  std::string_view key; // "<biome>-<sourceValue>" (Card::visualSlug)
  IllustrationTransform transform;
};

// Only monsters with a web CSS override appear here; all others use
// ILLUSTRATION_DEFAULT_MONSTER, exactly as in the web cascade.
inline constexpr MonsterIllustrationEntry MONSTER_ILLUSTRATION_TRANSFORMS[] = {
  {"forest-1", {-0.5f, -0.5f, 1.5f, false}},
  {"forest-2", {-0.5f, -0.5f, 0.8f, false}},
  {"forest-3", {-0.5f, -0.5f, 1.0f, false}},
  {"forest-4", {-0.55f, -0.25f, 1.0f, false}},
  {"forest-5", {-0.5f, -0.45f, 1.0f, false}},
  {"forest-6", {-0.5f, -0.4f, 1.25f, false}},
  {"forest-7", {-0.25f, -0.25f, 1.0f, true}},
  {"forest-8", {-0.3f, -0.35f, 1.0f, true}},
  {"forest-9", {-0.5f, -0.45f, 1.0f, false}},
  {"desert-1", {-0.5f, -0.45f, 1.25f, false}},
  {"desert-3", {-0.5f, -0.45f, 0.8f, false}},
  {"desert-4", {-0.6f, -0.25f, 1.0f, false}},
  {"desert-5", {-0.5f, -0.4f, 1.0f, false}},
  {"desert-6", {-0.25f, -0.4f, 1.0f, true}},
  {"desert-7", {-0.5f, -0.45f, 0.8f, false}},
  {"desert-8", {-0.5f, -0.4f, 1.0f, false}},
  {"desert-9", {-0.55f, -0.45f, 0.8f, false}},
  {"cave-1", {-0.5f, -0.35f, 0.8f, false}},
  {"cave-3", {-0.35f, -0.35f, 1.0f, true}},
  {"cave-6", {-0.55f, -0.45f, 1.0f, false}},
  {"cave-7", {-0.55f, -0.45f, 1.25f, false}},
  {"cave-9", {-0.45f, -0.45f, 0.8f, true}},
  {"enchanted_lands-2", {-0.5f, -0.45f, 1.0f, true}},
  {"enchanted_lands-3", {-0.5f, -0.35f, 1.0f, true}},
  {"enchanted_lands-4", {-0.5f, -0.45f, 1.0f, true}},
  {"enchanted_lands-5", {-0.65f, -0.45f, 1.0f, false}},
  {"enchanted_lands-6", {-0.5f, -0.45f, 1.0f, false}},
  {"enchanted_lands-7", {-0.5f, -0.45f, 0.8f, false}},
  {"enchanted_lands-8", {-0.5f, -0.45f, 0.8f, true}},
  {"enchanted_lands-9", {-0.45f, -0.4f, 1.0f, true}},
  {"abyss-3", {-0.5f, -0.4f, 0.8f, false}},
  {"abyss-4", {-0.5f, -0.25f, 1.0f, true}},
  {"abyss-5", {-0.6f, -0.4f, 1.0f, false}},
  {"abyss-6", {-0.45f, -0.5f, 1.0f, true}},
  {"abyss-7", {-0.5f, -0.4f, 1.0f, true}},
  {"abyss-8", {-0.3f, -0.3f, 1.0f, true}},
  {"abyss-9", {-0.4f, -0.4f, 1.25f, true}},
  {"abyss-10", {-0.5f, -0.4f, 1.0f, true}},
  {"abyss-11", {-0.5f, -0.4f, 1.0f, false}}, // shared CSS rule with abyss-12
  {"abyss-12", {-0.5f, -0.4f, 1.0f, false}},
  {"abyss-13", {-0.35f, -0.45f, 1.0f, true}},
  {"underworld-5", {-0.4f, -0.45f, 1.0f, true}},
  {"underworld-6", {-0.5f, -0.4f, 1.0f, false}},
  {"underworld-7", {-0.5f, -0.38f, 1.0f, false}},
  {"underworld-8", {-0.5f, -0.4f, 0.8f, false}},
  {"underworld-9", {-0.5f, -0.4f, 1.0f, false}},
  {"underworld-11", {-0.28f, -0.38f, 1.0f, true}},
  {"underworld-12", {-0.5f, -0.35f, 1.0f, true}},
  {"underworld-13", {-0.6f, -0.5f, 1.0f, false}},
  {"underworld-14", {-0.45f, -0.35f, 1.0f, true}},
};

inline IllustrationTransform monsterIllustrationTransform(std::string_view key) {
  for (const auto& entry : MONSTER_ILLUSTRATION_TRANSFORMS) {
    if (entry.key == key) {
      return entry.transform;
    }
  }
  return ILLUSTRATION_DEFAULT_MONSTER;
}

} // namespace game
