// src/tools/sim_core.cpp — Headless Monte Carlo runner core implementation
#include "tools/sim_core.h"

#include "logic/board_gen.h"
#include "logic/combat.h"
#include "logic/fog.h"
#include "logic/items.h"
#include "logic/level_config.h"
#include "logic/rng_utils.h"
#include "logic/trace.h"
#include "logic/turn_flow.h"

#include <algorithm>
#include <climits>

namespace game::tools {

std::string botPolicyName(BotPolicy policy) {
  switch (policy) {
  case BotPolicy::Random:
    return "random";
  case BotPolicy::Greedy:
    return "greedy";
  case BotPolicy::Cautious:
    return "cautious";
  }
  return "greedy";
}

namespace {

LevelConfig
configFor(const data::AllRegistries& regs, const SimConfig& config, const GameState& state) {
  if (state.inChest) {
    return logic::getChestConfig(state.chestType, state.currentLevel);
  }
  if (config.levelOverride.has_value()) {
    return config.levelOverride.value();
  }
  if (regs.levels.size() > 0) {
    return regs.levels.toLevelConfig(state.currentLevel);
  }
  return logic::getLevelConfig(state.currentLevel);
}

int chooseColumn(
  const GameState& state,
  const LevelConfig& activeConfig,
  std::mt19937& effectsRng,
  std::mt19937& botRng,
  BotPolicy policy,
  const std::vector<int>& legal
) {
  if (policy == BotPolicy::Random || legal.size() == 1) {
    if (policy == BotPolicy::Random) {
      return legal[logic::boundedBelow(botRng, static_cast<uint32_t>(legal.size()))];
    }
    return legal.front();
  }

  // Fog information set: the current row is never fogged in production
  // rendering (rowFog(row,row,n<=2) is always false), so scoring the played
  // card by identity is legitimate. The row BELOW can be fogged by Monster
  // Eye; trial scoring must not leak that passive monster's identity or
  // damage, so fogged passive slots are consumed in the clone before
  // trial-resolving (see per-candidate suppression below).
  int nbRowsHidden = logic::getNbRowsHidden(state.player.inventory.items);
  bool passiveFogged = logic::rowFog(state.currentRow + 1, state.currentRow, nbRowsHidden);

  const int hpWeight = (policy == BotPolicy::Cautious) ? 20 : 6;
  logic::PlayerSummary before = logic::summarizePlayer(state);
  int bestCol = legal.front();
  long long bestScore = LLONG_MIN;
  for (int col : legal) {
    GameState clone = state;
    if (
      passiveFogged && state.currentRow + 1 < static_cast<int>(clone.board.size()) &&
      col < static_cast<int>(clone.board[state.currentRow + 1].size())
    ) {
      clone.board[state.currentRow + 1][col].consumed = true; // hide passive identity
    }
    std::mt19937 cloneRng = effectsRng; // trial-resolve on a cloned stream
    (void)logic::playCard(clone, state.currentRow, col, cloneRng, activeConfig);
    logic::PlayerSummary after = logic::summarizePlayer(clone);
    logic::InventoryDiff diff = logic::diffInventory(before.inventorySlugs, after.inventorySlugs);
    long long score = static_cast<long long>(after.hp - before.hp) * hpWeight +
                      static_cast<long long>(after.shield - before.shield) * 2 +
                      static_cast<long long>(after.gold - before.gold) +
                      static_cast<long long>(diff.added.size()) * 5 -
                      static_cast<long long>(diff.removed.size()) * 2;
    if (clone.status == GameStatus::Win) {
      score += 10000;
    }
    if (clone.status == GameStatus::Lose) {
      score -= 10000;
    }
    // One-step lookahead on the *next* row's legality from the landing
    // column: a move that strands the hero with no legal drop next row is a
    // guaranteed stall, so it is priced near-losing. This uses only the
    // fog-visible landing column legality the player can also see.
    if (clone.status == GameStatus::Ready && logic::legalColumns(clone).empty()) {
      score -= 5000;
    }
    if (col == 1) {
      score += 2; // deterministic center preference breaks score ties human-like
    }
    if (score > bestScore) {
      bestScore = score;
      bestCol = col;
    }
  }
  return bestCol;
}

} // anonymous namespace

SimResult runSim(const data::AllRegistries& regs, uint32_t seed, const SimConfig& config) {
  SimResult result;
  result.seed = seed;
  result.reachedLevel.fill(false);

  // Purpose-split streams, or one legacy shared stream for parity debugging.
  std::mt19937 legacyRng(seed);
  std::mt19937 boardStore;
  std::mt19937 effectsStore;
  std::mt19937 botStore;
  std::mt19937* boardRng = &legacyRng;
  std::mt19937* effectsRng = &legacyRng;
  std::mt19937* botRng = &legacyRng;
  if (!config.legacySingleStream) {
    boardStore = logic::deriveStream(seed, "board");
    effectsStore = logic::deriveStream(seed, "effects");
    botStore = logic::deriveStream(seed, "bot");
    boardRng = &boardStore;
    effectsRng = &effectsStore;
    botRng = &botStore;
  }

  data::HeroData hero = regs.heroes.getHero(config.heroSlug);
  GameState state{};
  state.player.heroSlug = hero.slug;
  state.player.health.max = logic::calcMaxHp(state.player.inventory.items, hero.lifeMax);
  state.player.health.current = state.player.health.max;
  state.player.shield.value = hero.shield;
  state.player.gold.amount = 0;
  for (const auto& slug : hero.startingItems) {
    state.player.inventory.items.push_back(regs.items.getItem(slug));
  }
  state.currentLevel = std::clamp(config.startLevel, 1, 6);
  state.currentRow = 0;
  state.currentCol = 1;
  state.status = GameStatus::NotStarted;

  LevelConfig activeConfig = configFor(regs, config, state);
  auto generateNextBoard = [&]() {
    activeConfig = configFor(regs, config, state);
    // T043: same generation wiring as GameScreen (initial biome sampled
    // once, exit choices from not-done groups, chest back-card mode).
    logic::ensureInitialBiome(state, *boardRng);
    std::vector<std::string> exitChoices;
    if (!state.inChest && state.currentLevel < 6) {
      exitChoices = logic::nextLevelBiomeChoices(state.visitedBiomes, *boardRng);
    }
    auto generated = logic::generateBoard(
      activeConfig, state.currentLevel, state.currentBiome, exitChoices, state.inChest, *boardRng
    );
    state.board = std::move(generated.slots);
    state.currentBiome = generated.biome;
    state.currentRow = 0;
    state.currentCol = 1;
    data::enrichBoard(state.board, regs.cards, regs.items, state.currentBiome);
    state.status = GameStatus::Ready;
    int lvl = std::clamp(state.currentLevel, 1, 6);
    result.reachedLevel[static_cast<size_t>(lvl - 1)] = true;
  };

  generateNextBoard();
  result.startFingerprint = logic::boardFingerprint(state);

  int guard = 0;
  while (result.steps < config.maxSteps && guard < config.maxSteps * 4 + 1024) {
    ++guard;
    if (state.status == GameStatus::Win) {
      result.won = true;
      break;
    }
    if (state.status == GameStatus::Lose) {
      result.lost = true;
      break;
    }
    if (state.status == GameStatus::NotReady) {
      generateNextBoard();
      continue;
    }
    if (state.status != GameStatus::Ready) {
      result.stalled = true;
      break;
    }

    std::vector<int> legal = logic::legalColumns(state);
    if (legal.empty()) {
      result.stalled = true;
      break;
    }

    int col = chooseColumn(state, activeConfig, *effectsRng, *botRng, config.bot, legal);
    result.choices.push_back(col);
    logic::PlayerSummary before = logic::summarizePlayer(state);
    Card playedCard =
      state.board[static_cast<size_t>(state.currentRow)][static_cast<size_t>(col)].card;
    bool wasInChest = state.inChest;
    CardEffect effect = logic::playCard(state, state.currentRow, col, *effectsRng, activeConfig);
    // Chest exit restores the main board in place (T043): refresh the
    // active config from the chest config back to the main level config.
    if (wasInChest && !state.inChest) {
      activeConfig = configFor(regs, config, state);
    }
    data::enrichBoard(state.board, regs.cards, regs.items, state.currentBiome);
    logic::PlayerSummary after = logic::summarizePlayer(state);
    logic::InventoryDiff diff = logic::diffInventory(before.inventorySlugs, after.inventorySlugs);
    result.itemsPicked += static_cast<int>(diff.added.size());
    if (playedCard.cardType == CardType::Monster) {
      ++result.monstersKilled;
    }
    if (effect.monsterAttacked) {
      ++result.monstersKilled;
    }
    ++result.steps;
    (void)after;
  }

  if (state.status == GameStatus::Win) {
    result.won = true;
    result.stalled = false;
  } else if (state.status == GameStatus::Lose) {
    result.lost = true;
    result.stalled = false;
  } else if (result.steps >= config.maxSteps) {
    result.stalled = true;
  }

  logic::PlayerSummary finalSummary = logic::summarizePlayer(state);
  result.finalLevel = state.currentLevel;
  result.finalRow = state.currentRow;
  result.hp = finalSummary.hp;
  result.effectiveMaxHp = finalSummary.effectiveMaxHp;
  result.shield = finalSummary.shield;
  result.gold = finalSummary.gold;
  result.goldEarned = state.goldEarned;
  result.score = state.goldEarned + state.currentLevel * 10;
  result.finalFingerprint = logic::boardFingerprint(state);
  result.finalInventory = finalSummary.inventorySlugs;
  return result;
}

} // namespace game::tools
