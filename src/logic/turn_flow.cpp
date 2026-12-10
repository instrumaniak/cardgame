// src/logic/turn_flow.cpp — Turn sequence orchestrator implementation
// Pure game logic layer: no raylib includes, no I/O
#include "logic/turn_flow.h"

#include "core/slugs.h"
#include "logic/board_gen.h"
#include "logic/card_effects.h"
#include "logic/combat.h"
#include "logic/items.h"
#include "logic/level_config.h"

#include <algorithm>
#include <cmath>

namespace game::logic {

CardEffect playCard(GameState& gameState, int row, int col, std::mt19937& rng) {
  return playCard(gameState, row, col, rng, getLevelConfig(gameState.currentLevel));
}

CardEffect playCard(
  GameState& gameState, int row, int col, std::mt19937& rng, const LevelConfig& activeConfig
) {
  auto& player = gameState.player;
  auto& board = gameState.board;

  if (board.empty()) {
    return {};
  }
  if (row < 0 || row >= static_cast<int>(board.size())) {
    return {};
  }
  if (col < 0 || col >= static_cast<int>(board[row].size())) {
    return {};
  }
  if (row != gameState.currentRow) {
    return {};
  }
  if (std::abs(col - gameState.currentCol) > 1) {
    return {};
  }

  auto& slot = board[row][col];
  if (isEmptySlot(slot) || slot.consumed) {
    return {};
  }

  const Card& card = slot.card;

  // Resolve card effect — handles Monster/Shield/Heal/Gold player mutation
  CardEffect effect = resolveCard(card, player, player.inventory.items, rng);

  // Handle Item/Drop: add card to bag and check combos
  if (card.cardType == CardType::Item || card.cardType == CardType::Drop) {
    player.inventory.items.push_back(card);
    ComboResult combo = checkMonsterEggCombo(player.inventory.items);
    if (combo.triggered) {
      player.inventory.items = combo.newItems;
    }
  }

  // Carrot: +1 HP when moving to a different position
  if (hasItem(player.inventory.items, Cards::Carrot) && col != gameState.currentCol) {
    player.health.current += 1;
  }

  // Cap HP at effective max, clamp life and shield to >= 0
  int maxHp = calcMaxHp(player.inventory.items, player.health.max);
  player.health.current = std::min(player.health.current, maxHp);
  player.health.current = std::max(player.health.current, 0);
  player.shield.value = std::max(player.shield.value, 0);

  // Update hero position
  gameState.currentRow = row;
  gameState.currentCol = col;

  // Mark slot consumed
  slot.consumed = true;

  // Set HeroDrop status — special types override below
  gameState.status = GameStatus::HeroDrop;

  // Handle special card types that end the turn immediately
  switch (card.cardType) {
  case CardType::Biome:
    if (gameState.inChest) {
      // Chest exit (T043, web leave_place): restore the main board saved
      // on entry and advance one row via nextTurn (death check included).
      // Without a snapshot (scenario-imported chest states), fall back to
      // regenerating the main board at the current level.
      if (
        gameState.hasSavedBoard && !gameState.savedBoard.empty() &&
        gameState.savedRow + 1 < static_cast<int>(gameState.savedBoard.size())
      ) {
        gameState.board = gameState.savedBoard;
        gameState.currentRow = gameState.savedRow;
        gameState.currentCol = gameState.savedCol;
        gameState.savedBoard.clear();
        gameState.hasSavedBoard = false;
        gameState.inChest = false;
        gameState.chestType = "";
        nextTurn(gameState);
      } else {
        gameState.savedBoard.clear();
        gameState.hasSavedBoard = false;
        gameState.inChest = false;
        gameState.chestType = "";
        gameState.status = GameStatus::NotReady;
      }
      return effect;
    }
    // Main-board biome card (web next_level): record the visit, adopt the
    // chosen biome, apply level-transition item bonuses, advance level.
    // The caller regenerates the board on NotReady.
    gameState.visitedBiomes.push_back(card.slug);
    gameState.currentBiome = card.slug;
    applyAppleEffect(player.health, player.inventory.items);
    applyRingOfProtection(player.shield, player.inventory.items);
    gameState.currentLevel++;
    gameState.status = GameStatus::NotReady;
    return effect;
  case CardType::Place:
    // Snapshot the main board before the caller replaces it with the
    // chest board (T043). The played slot is already marked consumed.
    if (!gameState.inChest) {
      gameState.savedBoard = board;
      gameState.savedRow = gameState.currentRow;
      gameState.savedCol = gameState.currentCol;
      gameState.hasSavedBoard = true;
    }
    gameState.inChest = true;
    gameState.chestType = card.slug;
    gameState.status = GameStatus::NotReady;
    return effect;
  case CardType::EndCard:
    gameState.status = GameStatus::Win;
    gameState.goldEarned = player.gold.amount;
    return effect;
  default:
    break;
  }

  // Check for passive monster attack from the row below
  effect.monsterAttacked = checkMonsterPlay(gameState, rng, activeConfig);

  return effect;
}

bool checkMonsterPlay(GameState& gameState, std::mt19937& rng) {
  return checkMonsterPlay(gameState, rng, getLevelConfig(gameState.currentLevel));
}

bool checkMonsterPlay(GameState& gameState, std::mt19937& rng, const LevelConfig& activeConfig) {
  auto& player = gameState.player;
  auto& board = gameState.board;

  int nextRow = gameState.currentRow + 1;
  if (nextRow >= static_cast<int>(board.size())) {
    nextTurn(gameState);
    return false;
  }

  auto& nextSlot = board[nextRow][gameState.currentCol];
  if (isEmptySlot(nextSlot) || nextSlot.consumed || nextSlot.card.cardType != CardType::Monster) {
    nextTurn(gameState);
    return false;
  }

  // Invisibility cloak: dodge passive attack when life is even
  if (checkInvisibilityCloak(player.inventory.items, player.health.current)) {
    nextTurn(gameState);
    return false;
  }

  // Passive monster attack — resolveMonster calls applyDamage + applyAthelas
  // Ring-of-courage is handled inside applyDamage (adds shield when lifeAfterDamage == 1)
  resolveMonster(nextSlot.card, player, player.inventory.items);

  gameState.status = GameStatus::MonsterAttack;

  // Replace killed monster with loot from the active config (registry /
  // scenario / simulator override), never a re-derived level config.
  Card loot = spawnLoot(activeConfig, player.inventory.items, rng);
  nextSlot.card = loot;

  nextTurn(gameState);
  return true;
}

void nextTurn(GameState& gameState) {
  auto& player = gameState.player;

  // Death check — defensive safety-net. In practice, resolveMonster already
  // calls applyAthelas which handles non-combat deaths. This catches any
  // edge case where health reaches 0 through an unanticipated path.
  if (player.health.current <= 0) {
    if (hasItem(player.inventory.items, Cards::Athelas)) {
      player.health.current = 1;
      removeFirstItem(player.inventory.items, Cards::Athelas);
    } else {
      die(gameState);
      return;
    }
  }

  // Advance to next row and set Ready
  if (gameState.currentRow + 1 >= static_cast<int>(gameState.board.size())) {
    die(gameState);
    return;
  }
  gameState.currentRow++;
  gameState.status = GameStatus::Ready;
}

int die(GameState& gameState) {
  gameState.status = GameStatus::Lose;
  int reward = gameState.player.gold.amount / 2;
  gameState.goldEarned = reward;
  return reward;
}

} // namespace game::logic
