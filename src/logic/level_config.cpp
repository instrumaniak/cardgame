// src/logic/level_config.cpp — Level configuration implementation
// Pure game logic layer: no raylib includes
#include "logic/level_config.h"

#include "core/slugs.h"

#include <algorithm>

namespace game::logic {

LevelConfig getLevelConfig(int level) {
  // Level configs from spec/game/09-level-progression.md
  static const LevelConfig configs[6] = {
    // Level 1
    {15, {10, 15, 75}, 100, 33, 33, 33, 1, {1, 2, 3, 4, 5, 6, 7, 8, 9}},
    // Level 2
    {15, {10, 15, 75}, 107, 31, 31, 31, 1, {1, 2, 3, 4, 5, 6, 7, 8, 9}},
    // Level 3
    {15, {15, 20, 65}, 113, 29, 29, 29, 1, {1, 2, 3, 4, 5, 6, 7, 8, 9}},
    // Level 4
    {15, {15, 20, 65}, 113, 29, 29, 29, 1, {9, 9, 9, 10, 10, 11, 11, 11}},
    // Level 5
    {15, {15, 20, 65}, 100, 33, 33, 33, 1, {3, 4, 5, 6, 7, 8, 9, 10, 11, 12}},
    // Level 6
    {15, {25, 25, 50}, 107, 31, 31, 31, 1, {5, 6, 7, 8, 9, 10, 11, 12, 13}},
  };
  int idx = std::clamp(level - 1, 0, 5);
  return configs[idx];
}

LevelConfig getChestConfig(std::string_view chestType, int level) {
  if (chestType == Cards::GoldenChest) {
    // Web golden_chest rates: rows 3, cards/row 10/15/75 (T043).
    LevelConfig cfg{3, {10, 15, 75}, 0, 15, 15, 15, 55, {}};
    if (level == 5) {
      cfg.cardsPerRow = {20, 30, 50};
    }
    return cfg;
  }
  // Regular chest (default)
  LevelConfig cfg{2, {5, 10, 85}, 0, 10, 10, 10, 70, {}};
  if (level == 5) {
    cfg.cardsPerRow = {20, 30, 50};
  }
  return cfg;
}

std::vector<std::string> biomeGroup(int groupLevel) {
  static const std::vector<std::string> groups[3] = {
    {std::string(Cards::Forest),
     std::string(Cards::Cave),
     std::string(Cards::EnchantedLands),
     std::string(Cards::Desert)},     // group 1
    {std::string(Cards::Abyss)},      // group 2
    {std::string(Cards::Underworld)}, // group 3
  };

  if (groupLevel < 1 || groupLevel > 3) {
    return {};
  }
  return groups[groupLevel - 1];
}

std::vector<std::string>
nextLevelBiomeChoices(const std::vector<std::string>& visited, std::mt19937& rng) {
  for (int group = 1; group <= 3; ++group) {
    std::vector<std::string> candidates;
    for (const auto& biome : biomeGroup(group)) {
      if (std::find(visited.begin(), visited.end(), biome) == visited.end()) {
        candidates.push_back(biome);
      }
    }
    if (!candidates.empty()) {
      shufflePortable(candidates, rng);
      return candidates;
    }
  }
  return {};
}

std::string ensureInitialBiome(GameState& state, std::mt19937& rng) {
  if (!state.inChest && state.currentBiome.empty()) {
    std::vector<std::string> group = biomeGroup(1);
    if (!group.empty()) {
      uint32_t idx = boundedBelow(rng, static_cast<uint32_t>(group.size()));
      state.currentBiome = group[idx];
      state.visitedBiomes.push_back(state.currentBiome);
    }
  }
  return state.currentBiome;
}

} // namespace game::logic
