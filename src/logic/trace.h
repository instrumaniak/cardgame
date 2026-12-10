// src/logic/trace.h — Snapshot, fingerprint, and turn-trace records (T039)
// Pure game logic layer: no raylib includes, no I/O. JSONL/file writing lives
// in the debug layer; tracing here is record-building only and must never
// draw RNG or reorder events (callers may capture summaries freely).
#pragma once

#include "core/entities.h"
#include "core/types.h"

#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace game::logic {

// Point-in-time player summary used by traces, the inspector HUD, and bot
// scoring. Building one never touches the RNG.
struct PlayerSummary {
  int hp = 0;
  int baseMaxHp = 0;
  int effectiveMaxHp = 0;
  int shield = 0;
  int gold = 0;
  int currentLevel = 0;
  int currentRow = 0;
  int currentCol = 0;
  GameStatus status = GameStatus::NotStarted;
  bool athelasUsed = false;
  bool inChest = false;
  std::string chestType;
  std::string heroSlug;
  std::vector<std::string> inventorySlugs;
};

PlayerSummary summarizePlayer(const GameState& state);

// Multiset difference of inventory slugs (added/removed), sorted by slug.
struct InventoryDiff {
  std::vector<std::string> added;
  std::vector<std::string> removed;
};

InventoryDiff
diffInventory(const std::vector<std::string>& before, const std::vector<std::string>& after);

// Stable content hash over every board slot (placed/consumed/card fields).
// Used for replay fingerprints and the overlay-on/off parity gate.
uint64_t boardFingerprint(const GameState& state);

// Snapshot/restore of full run state including the RNG stream position.
StateSnapshot captureSnapshot(const GameState& state, const std::mt19937& rng);
void restoreSnapshot(const StateSnapshot& snapshot, GameState& state, std::mt19937& rng);

// One resolved turn: before/after player summaries plus the production
// CardEffect. Passive-monster damage and replacement loot are represented
// by the before/after diff (hp/shield/gold deltas, monsterAttacked flag).
struct TurnTrace {
  int row = -1;
  int col = -1;
  Card card;
  CardEffect effect;
  PlayerSummary before;
  PlayerSummary after;
  InventoryDiff inventoryDiff;
  uint64_t boardFingerprintAfter = 0;
};

TurnTrace makeTurnTrace(
  const PlayerSummary& before,
  int row,
  int col,
  const Card& card,
  const CardEffect& effect,
  const GameState& afterState
);

// Legal drop columns for the current row (production validity rules:
// placed, unconsumed, within one column). Like playCard itself this does
// not gate on GameStatus — callers check Ready first.
std::vector<int> legalColumns(const GameState& state);

} // namespace game::logic
