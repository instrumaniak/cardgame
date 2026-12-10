// src/logic/test_sim_core.cpp — T039 balance-sim core tests
#include "data/game_data.h"
#include "doctest/doctest.h"
#include "logic/board_gen.h"
#include "logic/combat.h"
#include "logic/rng_utils.h"
#include "logic/trace.h"
#include "logic/turn_flow.h"
#include "tools/sim_core.h"

#include <algorithm>

using namespace game;
using namespace game::tools;

TEST_CASE("sim: same seed is fully deterministic (split streams)") {
  data::AllRegistries regs = data::loadAllRegistries();
  SimConfig config;
  SimResult a = runSim(regs, 42, config);
  SimResult b = runSim(regs, 42, config);
  CHECK(a.startFingerprint == b.startFingerprint);
  CHECK(a.finalFingerprint == b.finalFingerprint);
  CHECK(a.choices == b.choices);
  CHECK(a.steps == b.steps);
  CHECK(a.won == b.won);
}

TEST_CASE("sim: legacy single-stream mode is deterministic") {
  data::AllRegistries regs = data::loadAllRegistries();
  SimConfig config;
  config.legacySingleStream = true;
  SimResult a = runSim(regs, 7, config);
  SimResult b = runSim(regs, 7, config);
  CHECK(a.finalFingerprint == b.finalFingerprint);
  CHECK(a.choices == b.choices);
}

TEST_CASE("sim: every run terminates with exactly one outcome") {
  data::AllRegistries regs = data::loadAllRegistries();
  for (BotPolicy bot : {BotPolicy::Random, BotPolicy::Greedy, BotPolicy::Cautious}) {
    SimConfig config;
    config.bot = bot;
    config.maxSteps = 2000;
    for (uint32_t seed = 0; seed < 20; ++seed) {
      SimResult r = runSim(regs, seed, config);
      int outcomes = (r.won ? 1 : 0) + (r.lost ? 1 : 0) + (r.stalled ? 1 : 0);
      CHECK(outcomes == 1);
      CHECK(r.steps <= config.maxSteps);
      CHECK(r.choices.size() == static_cast<size_t>(r.steps));
    }
  }
}

TEST_CASE("sim: recorded choices replay to the same final state (parity)") {
  data::AllRegistries regs = data::loadAllRegistries();
  SimConfig config;
  config.bot = BotPolicy::Greedy;
  SimResult sim = runSim(regs, 123, config);
  REQUIRE(sim.choices.size() == static_cast<size_t>(sim.steps));

  // Independent replay: same derived streams, production logic only, choices
  // taken from the recording instead of the bot.
  auto boardRng = logic::deriveStream(123, "board");
  auto effectsRng = logic::deriveStream(123, "effects");
  data::HeroData hero = regs.heroes.getHero(config.heroSlug);
  GameState state{};
  state.player.heroSlug = hero.slug;
  state.player.health.max = logic::calcMaxHp(state.player.inventory.items, hero.lifeMax);
  state.player.health.current = state.player.health.max;
  state.player.shield.value = hero.shield;
  for (const auto& slug : hero.startingItems) {
    state.player.inventory.items.push_back(regs.items.getItem(slug));
  }
  state.currentLevel = 1;
  state.currentRow = 0;
  state.currentCol = 1;
  state.status = GameStatus::NotStarted;

  auto generateNext = [&]() {
    LevelConfig cfg = state.inChest ? logic::getChestConfig(state.chestType, state.currentLevel)
                                    : regs.levels.toLevelConfig(state.currentLevel);
    logic::ensureInitialBiome(state, boardRng);
    std::vector<std::string> exitChoices;
    if (!state.inChest && state.currentLevel < 6) {
      exitChoices = logic::nextLevelBiomeChoices(state.visitedBiomes, boardRng);
    }
    auto generated = logic::generateBoard(
      cfg, state.currentLevel, state.currentBiome, exitChoices, state.inChest, boardRng
    );
    state.board = std::move(generated.slots);
    state.currentBiome = generated.biome;
    state.currentRow = 0;
    state.currentCol = 1;
    data::enrichBoard(state.board, regs.cards, regs.items, state.currentBiome);
    state.status = GameStatus::Ready;
    return cfg;
  };

  LevelConfig active = generateNext();
  size_t choiceIndex = 0;
  int guard = 0;
  while (guard++ < 100000) {
    if (state.status == GameStatus::Win || state.status == GameStatus::Lose) {
      break;
    }
    if (state.status == GameStatus::NotReady) {
      active = generateNext();
      continue;
    }
    if (state.status != GameStatus::Ready) {
      break;
    }
    if (choiceIndex >= sim.choices.size()) {
      break;
    }
    int col = sim.choices[choiceIndex++];
    auto legalNow = logic::legalColumns(state);
    CHECK(std::find(legalNow.begin(), legalNow.end(), col) != legalNow.end());
    bool wasInChest = state.inChest;
    (void)logic::playCard(state, state.currentRow, col, effectsRng, active);
    if (wasInChest && !state.inChest) {
      active = regs.levels.size() > 0 ? regs.levels.toLevelConfig(state.currentLevel)
                                      : logic::getLevelConfig(state.currentLevel);
    }
    data::enrichBoard(state.board, regs.cards, regs.items, state.currentBiome);
  }

  CHECK(choiceIndex == sim.choices.size());
  CHECK(logic::boardFingerprint(state) == sim.finalFingerprint);
  CHECK(state.currentLevel == sim.finalLevel);
  CHECK(state.player.gold.amount == sim.gold);
  CHECK(state.player.health.current == sim.hp);
  CHECK(state.player.shield.value == sim.shield);
  CHECK(state.currentRow == sim.finalRow);
  CHECK(state.goldEarned == sim.goldEarned);
  std::vector<std::string> replayInventory;
  for (const auto& item : state.player.inventory.items) {
    replayInventory.push_back(item.slug);
  }
  CHECK(replayInventory == sim.finalInventory);
  if (sim.won) {
    CHECK(state.status == GameStatus::Win);
  } else if (sim.lost) {
    CHECK(state.status == GameStatus::Lose);
  }
}

TEST_CASE("sim: legacy single-stream choices replay to the same final state") {
  data::AllRegistries regs = data::loadAllRegistries();
  SimConfig config;
  config.legacySingleStream = true;
  config.bot = BotPolicy::Greedy;
  SimResult sim = runSim(regs, 7, config);
  REQUIRE(sim.choices.size() == static_cast<size_t>(sim.steps));

  std::mt19937 single(7);
  data::HeroData hero = regs.heroes.getHero(config.heroSlug);
  GameState state{};
  state.player.heroSlug = hero.slug;
  state.player.health.max = logic::calcMaxHp(state.player.inventory.items, hero.lifeMax);
  state.player.health.current = state.player.health.max;
  state.player.shield.value = hero.shield;
  for (const auto& slug : hero.startingItems) {
    state.player.inventory.items.push_back(regs.items.getItem(slug));
  }
  state.currentLevel = 1;
  state.currentRow = 0;
  state.currentCol = 1;
  state.status = GameStatus::NotStarted;

  auto generateNext = [&]() {
    LevelConfig cfg = state.inChest ? logic::getChestConfig(state.chestType, state.currentLevel)
                                    : regs.levels.toLevelConfig(state.currentLevel);
    logic::ensureInitialBiome(state, single);
    std::vector<std::string> exitChoices;
    if (!state.inChest && state.currentLevel < 6) {
      exitChoices = logic::nextLevelBiomeChoices(state.visitedBiomes, single);
    }
    auto generated = logic::generateBoard(
      cfg, state.currentLevel, state.currentBiome, exitChoices, state.inChest, single
    );
    state.board = std::move(generated.slots);
    state.currentBiome = generated.biome;
    state.currentRow = 0;
    state.currentCol = 1;
    data::enrichBoard(state.board, regs.cards, regs.items, state.currentBiome);
    state.status = GameStatus::Ready;
    return cfg;
  };

  LevelConfig active = generateNext();
  size_t choiceIndex = 0;
  int guard = 0;
  while (guard++ < 100000) {
    if (state.status == GameStatus::Win || state.status == GameStatus::Lose) {
      break;
    }
    if (state.status == GameStatus::NotReady) {
      active = generateNext();
      continue;
    }
    if (state.status != GameStatus::Ready || choiceIndex >= sim.choices.size()) {
      break;
    }
    int col = sim.choices[choiceIndex++];
    auto legalNow = logic::legalColumns(state);
    CHECK(std::find(legalNow.begin(), legalNow.end(), col) != legalNow.end());
    bool wasInChest = state.inChest;
    (void)logic::playCard(state, state.currentRow, col, single, active);
    if (wasInChest && !state.inChest) {
      active = regs.levels.size() > 0 ? regs.levels.toLevelConfig(state.currentLevel)
                                      : logic::getLevelConfig(state.currentLevel);
    }
    data::enrichBoard(state.board, regs.cards, regs.items, state.currentBiome);
  }
  CHECK(choiceIndex == sim.choices.size());
  CHECK(logic::boardFingerprint(state) == sim.finalFingerprint);
  CHECK(state.player.health.current == sim.hp);
}

TEST_CASE("sim: some greedy runs cross into level 2 (config recompute path)") {
  data::AllRegistries regs = data::loadAllRegistries();
  SimConfig config;
  bool crossed = false;
  for (uint32_t seed = 0; seed < 50 && !crossed; ++seed) {
    SimResult r = runSim(regs, seed, config);
    if (r.reachedLevel[1]) {
      crossed = true;
    }
  }
  CHECK(crossed);
}

TEST_CASE("sim: level override changes outcomes (active config threaded)") {
  data::AllRegistries regs = data::loadAllRegistries();
  SimConfig base;
  SimResult gentle = runSim(regs, 42, base);

  SimConfig harsh;
  LevelConfig overrideCfg = regs.levels.toLevelConfig(1);
  overrideCfg.monsterRate = 100000; // almost every card a monster after row 0
  overrideCfg.shieldRate = 0;
  overrideCfg.healRate = 0;
  overrideCfg.goldRate = 0;
  overrideCfg.itemRate = 0;
  harsh.levelOverride = overrideCfg;
  SimResult brutal = runSim(regs, 42, harsh);

  // The override must at least change the generated board stream outcome.
  CHECK(gentle.startFingerprint != brutal.startFingerprint);
}

TEST_CASE("sim: unknown hero falls back to lookup defaults without crashing") {
  data::AllRegistries regs = data::loadAllRegistries();
  SimConfig config;
  config.heroSlug = "no-such-hero";
  config.maxSteps = 100;
  SimResult r = runSim(regs, 1, config);
  CHECK(r.steps <= 100);
}

TEST_CASE("sim: no stalls and level 6 reachable (T043 completability)") {
  data::AllRegistries regs = data::loadAllRegistries();

  // Greedy headless-knight seeds 0..99: never stall (empty legal-move set
  // or non-terminal status) — the pre-T043 sparse-row softlock is gone.
  SimConfig config;
  for (uint32_t seed = 0; seed < 100; ++seed) {
    SimResult r = runSim(regs, seed, config);
    CHECK_FALSE(r.stalled);
    CHECK_FALSE(r.choices.empty());
  }

  // Thief greedy runs eventually reach level 6 (End card board) and some
  // runs win outright; either proves the full progression is playable.
  SimConfig thief;
  thief.heroSlug = "thief";
  bool reachedFinal = false;
  bool wonAny = false;
  for (uint32_t seed = 0; seed < 2000 && !reachedFinal; ++seed) {
    SimResult r = runSim(regs, seed, thief);
    CHECK_FALSE(r.stalled);
    if (r.reachedLevel[5]) {
      reachedFinal = true;
      wonAny = r.won;
    }
  }
  CHECK(reachedFinal);
  (void)wonAny;
}
