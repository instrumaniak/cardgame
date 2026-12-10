// src/tools/balance_sim.cpp — Headless Monte Carlo balance simulator (T039)
// Drives production logic via tools/sim_core against the shipped JSON
// registries. No raylib library is linked. Output is JSONL: one header
// record (streams version, config, primary metric declaration) followed by
// one record per run. Aggregate reports are offline (tools/lab/report_sim.py).
#include "core/paths.h"
#include "data/game_data.h"
#include "logic/rng_utils.h"
#include "tools/sim_core.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

using json = nlohmann::json;

namespace {

struct Cli {
  std::string hero = "headless-knight";
  std::string bot = "greedy";
  int runs = 100;
  uint32_t seedStart = 0;
  int startLevel = 1;
  int maxSteps = 10000;
  bool legacySingleStream = false;
  std::string outPath;
  std::vector<std::pair<std::string, std::string>> overrides;
};

void printUsage() {
  std::cerr << "usage: balance_sim [--hero SLUG] [--bot random|greedy|cautious] [--runs N]\n"
            << "                   [--seed-start N] [--start-level 1-6] [--max-steps N]\n"
            << "                   [--legacy-single-stream] [--out FILE]\n"
            << "                   [--set monster_rate=120 ...]  (keys: rows, monster_rate,\n"
            << "                    shield_rate, heal_rate, gold_rate, item_rate,\n"
            << "                    cards_per_row_0/1/2, monster_values=9,10,11)\n";
}

bool parseArgs(int argc, char* argv[], Cli& cli) {
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    auto nextValue = [&](const char* flag) -> std::string {
      if (i + 1 >= argc) {
        std::cerr << "missing value for " << flag << "\n";
        return "";
      }
      return argv[++i];
    };
    if (arg == "--hero") {
      cli.hero = nextValue("--hero");
    } else if (arg == "--bot") {
      cli.bot = nextValue("--bot");
    } else if (arg == "--runs") {
      cli.runs = std::atoi(nextValue("--runs").c_str());
    } else if (arg == "--seed-start") {
      cli.seedStart =
        static_cast<uint32_t>(std::strtoul(nextValue("--seed-start").c_str(), nullptr, 10));
    } else if (arg == "--start-level") {
      cli.startLevel = std::atoi(nextValue("--start-level").c_str());
    } else if (arg == "--max-steps") {
      cli.maxSteps = std::atoi(nextValue("--max-steps").c_str());
    } else if (arg == "--out") {
      cli.outPath = nextValue("--out");
    } else if (arg == "--legacy-single-stream") {
      cli.legacySingleStream = true;
    } else if (arg == "--set") {
      std::string kv = nextValue("--set");
      auto eq = kv.find('=');
      if (eq == std::string::npos) {
        std::cerr << "--set expects key=value, got '" << kv << "'\n";
        return false;
      }
      cli.overrides.emplace_back(kv.substr(0, eq), kv.substr(eq + 1));
    } else if (arg == "--help" || arg == "-h") {
      printUsage();
      return false;
    } else {
      std::cerr << "unknown argument: " << arg << "\n";
      return false;
    }
  }
  return true;
}

bool applyOverrides(Cli& cli, game::LevelConfig& base) {
  for (const auto& [key, value] : cli.overrides) {
    try {
      if (key == "rows") {
        base.rows = std::stoi(value);
      } else if (key == "monster_rate") {
        base.monsterRate = std::stoi(value);
      } else if (key == "shield_rate") {
        base.shieldRate = std::stoi(value);
      } else if (key == "heal_rate") {
        base.healRate = std::stoi(value);
      } else if (key == "gold_rate") {
        base.goldRate = std::stoi(value);
      } else if (key == "item_rate") {
        base.itemRate = std::stoi(value);
      } else if (key == "cards_per_row_0") {
        base.cardsPerRow[0] = std::stoi(value);
      } else if (key == "cards_per_row_1") {
        base.cardsPerRow[1] = std::stoi(value);
      } else if (key == "cards_per_row_2") {
        base.cardsPerRow[2] = std::stoi(value);
      } else if (key == "monster_values") {
        base.monsterValues.clear();
        size_t start = 0;
        while (start <= value.size()) {
          auto comma = value.find(',', start);
          std::string part =
            value.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
          if (!part.empty()) {
            base.monsterValues.push_back(std::stoi(part));
          }
          if (comma == std::string::npos) {
            break;
          }
          start = comma + 1;
        }
      } else {
        std::cerr << "unknown --set key: " << key << "\n";
        return false;
      }
    } catch (...) {
      std::cerr << "bad --set value for " << key << ": " << value << "\n";
      return false;
    }
  }
  // Post-validation mirrors scenario rules: sane ranges + the first-row
  // and spawn-loot rate subsets must be non-degenerate.
  auto inRange = [](int v, int lo, int hi) { return v >= lo && v <= hi; };
  bool ratesOk = inRange(base.rows, 1, 100) && inRange(base.monsterRate, 0, 1000000) &&
                 inRange(base.shieldRate, 0, 1000000) && inRange(base.healRate, 0, 1000000) &&
                 inRange(base.goldRate, 0, 1000000) && inRange(base.itemRate, 0, 1000000);
  long long firstRow =
    static_cast<long long>(base.shieldRate) + base.healRate + base.goldRate + base.itemRate;
  long long loot =
    static_cast<long long>(base.monsterRate) + base.shieldRate + base.healRate + base.goldRate;
  long long cpr =
    static_cast<long long>(base.cardsPerRow[0]) + base.cardsPerRow[1] + base.cardsPerRow[2];
  for (int v : base.monsterValues) {
    if (!inRange(v, 0, 100000)) {
      ratesOk = false;
    }
  }
  if (!ratesOk || firstRow <= 0 || loot <= 0 || cpr <= 0) {
    std::cerr << "--set overrides invalid (rows/rates out of range or degenerate subsets)\n";
    return false;
  }
  return true;
}

} // anonymous namespace

int main(int argc, char* argv[]) {
  Cli cli;
  if (!parseArgs(argc, argv, cli)) {
    return 2;
  }
  if (cli.runs <= 0 || cli.maxSteps <= 0 || cli.startLevel < 1 || cli.startLevel > 6) {
    std::cerr << "invalid --runs/--max-steps/--start-level\n";
    return 2;
  }

  game::tools::BotPolicy bot = game::tools::BotPolicy::Greedy;
  if (cli.bot == "random") {
    bot = game::tools::BotPolicy::Random;
  } else if (cli.bot == "greedy") {
    bot = game::tools::BotPolicy::Greedy;
  } else if (cli.bot == "cautious") {
    bot = game::tools::BotPolicy::Cautious;
  } else {
    std::cerr << "unknown --bot: " << cli.bot << "\n";
    return 2;
  }

  game::data::AllRegistries regs = game::data::loadAllRegistries();
  if (!regs.diagnostics.ok()) {
    for (const auto& e : regs.diagnostics.errors) {
      std::cerr << "DATA: " << e << "\n";
    }
    return 1;
  }
  if (!regs.heroes.hasHero(cli.hero)) {
    std::cerr << "unknown hero slug: " << cli.hero << "\n";
    return 2;
  }

  game::tools::SimConfig config;
  config.heroSlug = cli.hero;
  config.bot = bot;
  config.startLevel = cli.startLevel;
  config.maxSteps = cli.maxSteps;
  config.legacySingleStream = cli.legacySingleStream;
  if (!cli.overrides.empty()) {
    game::LevelConfig base = regs.levels.toLevelConfig(cli.startLevel);
    if (!applyOverrides(cli, base)) {
      return 2;
    }
    config.levelOverride = base;
  }

  std::ofstream out;
  std::ostream* stream = &std::cout;
  if (!cli.outPath.empty()) {
    std::error_code ec;
    std::filesystem::path outFile(cli.outPath);
    if (outFile.has_parent_path()) {
      std::filesystem::create_directories(outFile.parent_path(), ec);
    }
    out.open(cli.outPath);
    if (!out.is_open()) {
      std::cerr << "cannot open output: " << cli.outPath << "\n";
      return 1;
    }
    stream = &out;
  }

  json header;
  header["record"] = "header";
  header["hero"] = cli.hero;
  header["bot"] = cli.bot;
  header["runs"] = cli.runs;
  header["seed_start"] = cli.seedStart;
  header["start_level"] = cli.startLevel;
  header["max_steps"] = cli.maxSteps;
  header["legacy_single_stream"] = cli.legacySingleStream;
  header["rng_streams_version"] = game::logic::kRngStreamsVersion;
  header["streams"] = cli.legacySingleStream ? std::vector<std::string>{"LEGACY_SINGLE"}
                                             : std::vector<std::string>{"BOARD", "EFFECTS", "BOT"};
  header["primary_metric"] = "win_rate";
  header["holdout_seed_offset"] = 1000000;
  json overridesJson = json::object();
  for (const auto& [k, v] : cli.overrides) {
    overridesJson[k] = v;
  }
  header["level_overrides"] = overridesJson;
  *stream << header.dump() << "\n";

  int wins = 0;
  int stalls = 0;
  for (int i = 0; i < cli.runs; ++i) {
    uint32_t seed = cli.seedStart + static_cast<uint32_t>(i);
    game::tools::SimResult result = game::tools::runSim(regs, seed, config);
    if (result.won) {
      ++wins;
    }
    if (result.stalled) {
      ++stalls;
    }
    json rec;
    rec["record"] = "run";
    rec["seed"] = seed;
    rec["won"] = result.won;
    rec["lost"] = result.lost;
    rec["stalled"] = result.stalled;
    rec["steps"] = result.steps;
    rec["final_level"] = result.finalLevel;
    rec["final_row"] = result.finalRow;
    rec["hp"] = result.hp;
    rec["effective_max_hp"] = result.effectiveMaxHp;
    rec["shield"] = result.shield;
    rec["gold"] = result.gold;
    rec["gold_earned"] = result.goldEarned;
    rec["score"] = result.score;
    rec["items_picked"] = result.itemsPicked;
    rec["monsters_killed"] = result.monstersKilled;
    rec["start_fingerprint"] = result.startFingerprint;
    rec["final_fingerprint"] = result.finalFingerprint;
    rec["reached_levels"] = result.reachedLevel;
    rec["choices"] = result.choices;
    *stream << rec.dump() << "\n";
  }
  std::cerr << "balance_sim: " << cli.runs << " runs, wins=" << wins << " stalls=" << stalls
            << " win_rate=" << (cli.runs > 0 ? static_cast<double>(wins) / cli.runs : 0.0) << "\n";
  return 0;
}
