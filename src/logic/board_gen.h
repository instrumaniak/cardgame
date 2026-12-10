// src/logic/board_gen.h — Board generation from LevelConfig
// Pure game logic layer: no raylib includes
#pragma once

#include "core/entities.h"
#include "core/types.h"
#include "logic/level_config.h"
#include "logic/rng_utils.h"

#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace game::logic {

struct GeneratedBoard {
  std::vector<std::vector<CardSlot>> slots;
  std::string biome;
  bool hasEndCard = false;
};

// Weighted random selection using cumulative distribution.
// Portable: the roll comes from boundedBelow() on raw mt19937 output, never
// from std::uniform_int_distribution (implementation-defined). Degenerate
// inputs (empty list, non-positive total weight) return the first entry
// instead of invoking UB; strict data validation rejects them upstream.
template <typename T>
T weightedPick(const std::vector<std::pair<T, int>>& rates, std::mt19937& rng) {
  if (rates.empty()) {
    return T{};
  }
  long long total = 0;
  for (const auto& [val, weight] : rates) {
    if (weight > 0) {
      total += weight;
    }
  }
  if (total <= 0) {
    return rates.front().first;
  }
  if (total > 0xFFFFFFFFLL) {
    // Defensive only: validated configs cap every weight (see strict
    // loaders / scenario / sim CLI), so totals fit in uint32_t.
    return rates.front().first;
  }
  uint32_t roll = boundedBelow(rng, static_cast<uint32_t>(total));
  long long cumulative = 0;
  for (const auto& [val, weight] : rates) {
    if (weight <= 0) {
      continue;
    }
    cumulative += weight;
    if (roll < cumulative) {
      return val;
    }
  }
  return rates.back().first; // unreachable for total > 0
}

// Generate a full board (T043 web rules).
// - `biomeSlug` is the current biome (monster art; chest back-card slug).
//   Empty falls back by level (abyss below 3, underworld from 3).
// - `exitBiomeChoices` are the main board's last-row biome cards
//   (1 -> centre, 2 -> edges, >=3 -> all slots); ignored on level 6
//   (End card centre) and inside chests (back card centre).
// - `inChest` selects chest generation: no places/items/boss seeded,
//   sparse rows use the same reachability patterns as the main board.
GeneratedBoard generateBoard(
  const LevelConfig& config,
  int level,
  const std::string& biomeSlug,
  const std::vector<std::string>& exitBiomeChoices,
  bool inChest,
  std::mt19937& rng
);

// Spawn a random loot card after killing a monster
// Rates are modified by player items: horn(+20 heal), scales(+20 shield), fossil(+10 monster)
Card spawnLoot(const LevelConfig& config, const std::vector<Card>& items, std::mt19937& rng);

} // namespace game::logic
