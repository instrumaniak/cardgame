// src/logic/level_config.h — Level configuration helpers for all 6 levels and chest sub-locations
// Pure game logic layer: no raylib includes
#pragma once

#include "core/entities.h"
#include "core/types.h"
#include "logic/rng_utils.h"

#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace game::logic {

// Level configuration lookup (levels 1-6)
LevelConfig getLevelConfig(int level);

// Chest sub-location configuration (regular and golden chests)
LevelConfig getChestConfig(std::string_view chestType, int level);

// Biome groups by their data-file level (T043, web semantics): group 1
// holds the four opening biomes, groups 2/3 the singletons. These groups
// are NOT game levels — progression offers the lowest group that still
// has an unvisited biome (see nextLevelBiomeChoices).
std::vector<std::string> biomeGroup(int groupLevel);

// Exit-card choices for the main board's last row (T043): not-done biomes
// of the lowest group with any remaining, shuffled. Empty when every
// biome has been visited (level 6 places the End card instead).
std::vector<std::string>
nextLevelBiomeChoices(const std::vector<std::string>& visited, std::mt19937& rng);

// Run-start biome (T043): when a main-location state has no current biome
// yet, sample one from group 1 and record it as visited (web init_game).
// No-op inside chests or when a biome is already set. Returns the
// state's current biome afterwards.
std::string ensureInitialBiome(GameState& state, std::mt19937& rng);

} // namespace game::logic
