// src/logic/trace.cpp — Snapshot, fingerprint, and turn-trace records
#include "logic/trace.h"

#include "logic/combat.h"

#include <algorithm>
#include <map>

namespace game::logic {

namespace {

void mixHash(uint64_t& hash, uint64_t value) {
  // FNV-1a step over one 64-bit word.
  hash ^= value;
  hash *= 1099511628211ULL;
}

void mixString(uint64_t& hash, const std::string& text) {
  for (unsigned char c : text) {
    hash ^= c;
    hash *= 1099511628211ULL;
  }
  mixHash(hash, 0xffULL);
}

} // anonymous namespace

PlayerSummary summarizePlayer(const GameState& state) {
  PlayerSummary summary;
  summary.hp = state.player.health.current;
  summary.baseMaxHp = state.player.health.max;
  summary.effectiveMaxHp = calcMaxHp(state.player.inventory.items, state.player.health.max);
  summary.shield = state.player.shield.value;
  summary.gold = state.player.gold.amount;
  summary.currentLevel = state.currentLevel;
  summary.currentRow = state.currentRow;
  summary.currentCol = state.currentCol;
  summary.status = state.status;
  summary.athelasUsed = state.player.athelasUsed;
  summary.inChest = state.inChest;
  summary.chestType = state.chestType;
  summary.heroSlug = state.player.heroSlug;
  summary.inventorySlugs.reserve(state.player.inventory.items.size());
  for (const auto& item : state.player.inventory.items) {
    summary.inventorySlugs.push_back(item.slug);
  }
  return summary;
}

InventoryDiff
diffInventory(const std::vector<std::string>& before, const std::vector<std::string>& after) {
  std::map<std::string, int> delta;
  for (const auto& slug : before) {
    delta[slug] -= 1;
  }
  for (const auto& slug : after) {
    delta[slug] += 1;
  }
  InventoryDiff diff;
  for (const auto& [slug, count] : delta) {
    for (int i = 0; i < count; ++i) {
      diff.added.push_back(slug);
    }
    for (int i = 0; i < -count; ++i) {
      diff.removed.push_back(slug);
    }
  }
  return diff;
}

uint64_t boardFingerprint(const GameState& state) {
  // Board-scoped by design (player divergences are captured by TurnTrace
  // summaries and sim run records). FNV-1a offset basis.
  uint64_t hash = 14695981039346656037ULL;
  mixHash(hash, static_cast<uint64_t>(state.board.size()));
  mixHash(hash, static_cast<uint64_t>(state.currentLevel));
  mixHash(hash, static_cast<uint64_t>(state.currentRow));
  mixHash(hash, static_cast<uint64_t>(state.currentCol));
  mixString(hash, state.currentBiome);
  for (const auto& row : state.board) {
    mixHash(hash, static_cast<uint64_t>(row.size()));
    for (const auto& slot : row) {
      mixHash(hash, slot.placed ? 1 : 0);
      mixHash(hash, slot.consumed ? 1 : 0);
      mixHash(hash, slot.revealed ? 1 : 0);
      mixHash(hash, static_cast<uint64_t>(static_cast<int>(slot.card.cardType)));
      mixHash(hash, static_cast<uint64_t>(static_cast<long long>(slot.card.value)));
      mixString(hash, slot.card.slug);
      mixString(hash, slot.card.name);
      mixString(hash, slot.card.description);
      mixHash(hash, static_cast<uint64_t>(static_cast<long long>(slot.card.spriteX)));
      mixHash(hash, static_cast<uint64_t>(static_cast<long long>(slot.card.spriteY)));
      mixHash(hash, static_cast<uint64_t>(static_cast<long long>(slot.card.spriteW)));
      mixHash(hash, static_cast<uint64_t>(static_cast<long long>(slot.card.spriteH)));
    }
  }
  return hash;
}

StateSnapshot captureSnapshot(const GameState& state, const std::mt19937& rng) {
  return StateSnapshot{state, rng};
}

void restoreSnapshot(const StateSnapshot& snapshot, GameState& state, std::mt19937& rng) {
  state = snapshot.state;
  rng = snapshot.rng;
}

TurnTrace makeTurnTrace(
  const PlayerSummary& before,
  int row,
  int col,
  const Card& card,
  const CardEffect& effect,
  const GameState& afterState
) {
  TurnTrace trace;
  trace.row = row;
  trace.col = col;
  trace.card = card;
  trace.effect = effect;
  trace.before = before;
  trace.after = summarizePlayer(afterState);
  trace.inventoryDiff = diffInventory(before.inventorySlugs, trace.after.inventorySlugs);
  trace.boardFingerprintAfter = boardFingerprint(afterState);
  return trace;
}

std::vector<int> legalColumns(const GameState& state) {
  std::vector<int> columns;
  if (state.board.empty()) {
    return columns;
  }
  if (state.currentRow < 0 || state.currentRow >= static_cast<int>(state.board.size())) {
    return columns;
  }
  const auto& rowSlots = state.board[static_cast<size_t>(state.currentRow)];
  for (int col = 0; col < static_cast<int>(rowSlots.size()); ++col) {
    const CardSlot& slot = rowSlots[static_cast<size_t>(col)];
    int dist = col - state.currentCol;
    if (dist < 0) {
      dist = -dist;
    }
    if (!isEmptySlot(slot) && !slot.consumed && dist <= 1) {
      columns.push_back(col);
    }
  }
  return columns;
}

} // namespace game::logic
