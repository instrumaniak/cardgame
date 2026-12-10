// src/core/entities.h — Entity structs that compose components
#pragma once

#include "core/components.h"
#include "core/types.h"

#include <random>
#include <string>
#include <vector>

namespace game {

struct PlayerState {
  HealthData health;
  ShieldData shield;
  GoldData gold;
  InventoryData inventory;
  std::string heroSlug;
  bool athelasUsed = false;
};

struct CardSlot {
  Card card;
  bool revealed;
  bool consumed = false;
  bool placed = false;
};

// Only slots explicitly filled during board generation are real cards. Default
// slots are unused — never infer emptiness from card fields, because legitimate
// items, chests, biomes and the end card are all zero-valued.
inline bool isEmptySlot(const CardSlot& slot) {
  return !slot.placed;
}

struct VisualEffect {
  EffectType type;
  AnimState anim;
  float x, y;
  float value;
};

struct GameState {
  PlayerState player;
  std::vector<std::vector<CardSlot>> board;
  GameStatus status;
  int currentLevel;
  int currentRow;
  int currentCol;
  int goldEarned;
  std::vector<std::string> visitedBiomes;
  std::string currentBiome;
  bool inChest;
  int chestRowsRemaining;
  std::string chestType;
  // Main-board snapshot taken when entering a chest (T043, web per-location
  // board state): restored (and advanced one row) when the chest's exit
  // biome card is played. Empty outside chests / scenario-imported states.
  std::vector<std::vector<CardSlot>> savedBoard;
  int savedRow = 0;
  int savedCol = 1;
  bool hasSavedBoard = false;
  std::vector<VisualEffect> effects;
};

// Full restorable run state (T039 snapshot core). Lives in core because both
// screens/debug tooling and the headless simulator consume it; capture and
// restore helpers live in logic/trace.h. The active LevelConfig fields are
// set by GameScreen (the logic capture helper only knows state+rng) so
// restoring never pairs a board with the wrong loot config.
struct StateSnapshot {
  GameState state;
  std::mt19937 rng;
  LevelConfig activeConfig{};
  bool hasActiveConfig = false;
};

} // namespace game
