// src/tools/sim_core.h — Headless Monte Carlo runner core (T039 slice h)
// Drives production logic only (generateBoard/playCard/enrichBoard); no
// rules are re-modelled. Bots score by trial-resolving clones through
// production playCard. Card identity for the played card is legitimately
// visible (the current row is never fogged in production rendering), and
// when Monster Eye fogs the row below, trial scoring suppresses the
// passive monster so its identity/damage cannot leak. Known limitation:
// trial clones share the paired stochastic draw (ruby/loot), so greedy
// bots are clairvoyant about proc outcomes — results are mechanical
// diagnostics, not human-plausible play. No raylib library is linked.
#pragma once

#include "core/entities.h"
#include "core/types.h"
#include "data/game_data.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace game::tools {

enum class BotPolicy { Random, Greedy, Cautious };

struct SimConfig {
  std::string heroSlug = "headless-knight";
  BotPolicy bot = BotPolicy::Greedy;
  int startLevel = 1;
  int maxSteps = 10000;
  bool legacySingleStream = false;
  // Applied to every non-chest level config (sweeps exercise the threaded
  // active config, including spawnLoot rates).
  std::optional<LevelConfig> levelOverride;
};

struct SimResult {
  uint32_t seed = 0;
  bool won = false;
  bool lost = false;
  bool stalled = false;
  int steps = 0;
  int finalLevel = 0;
  int finalRow = 0;
  int hp = 0;
  int effectiveMaxHp = 0;
  int shield = 0;
  int gold = 0;
  int goldEarned = 0;
  int score = 0;
  // Net inventory additions per turn (egg combo counts as the created
  // omelette; removals/consumptions are not counted here).
  int itemsPicked = 0;
  int monstersKilled = 0; // active monster resolves + passive replacements
  uint64_t startFingerprint = 0;
  uint64_t finalFingerprint = 0;
  std::vector<std::string> finalInventory;
  // Per-level at-risk tracking: true when this run reached the level board.
  std::array<bool, 6> reachedLevel{};
  std::vector<int> choices; // chosen column per step, for replay/parity tests
};

// Runs one deterministic game from `seed`. With legacySingleStream the board,
// effects, and bot all share one engine (mirrors GameScreen::_rng); otherwise
// BOARD/EFFECTS/BOT streams are derived from the master seed (version in
// logic::kRngStreamsVersion, recorded by the CLI header).
SimResult runSim(const data::AllRegistries& regs, uint32_t seed, const SimConfig& config);

std::string botPolicyName(BotPolicy policy);

} // namespace game::tools
