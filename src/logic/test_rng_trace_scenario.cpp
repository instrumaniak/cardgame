// src/logic/test_rng_trace_scenario.cpp — T039 portable RNG, trace, scenario tests
#include "core/slugs.h"
#include "data/game_data.h"
#include "doctest/doctest.h"
#include "logic/board_gen.h"
#include "logic/card_effects.h"
#include "logic/rng_utils.h"
#include "logic/scenario.h"
#include "logic/trace.h"
#include "logic/turn_flow.h"

#include <algorithm>
#include <set>

using namespace game;
using namespace game::logic;

namespace {

GameState makeTwoRowState() {
  GameState state{};
  state.player.health = {10, 10};
  state.player.shield = {0};
  state.player.gold = {0};
  state.player.heroSlug = std::string(Heroes::HeadlessKnight);
  state.currentLevel = 1;
  state.currentRow = 0;
  state.currentCol = 1;
  state.status = GameStatus::Ready;
  state.board.assign(2, std::vector<CardSlot>(3));
  return state;
}

CardSlot placed(Card card) {
  return CardSlot{std::move(card), false, false, true};
}

} // anonymous namespace

TEST_CASE("portable RNG: boundedBelow golden vector for mt19937(42)") {
  std::mt19937 rng(42);
  const uint32_t expected[] = {42, 67, 76, 14, 26, 35, 20, 24, 50, 13};
  for (uint32_t want : expected) {
    CHECK(boundedBelow(rng, 100) == want);
  }
}

TEST_CASE("portable RNG: rejection sampling golden vector (bound > 2^31)") {
  // Bound 3,000,000,001 rejects ~30% of raw draws; a plain modulo
  // implementation diverges on the second value (421126067 vs 421126066
  // is wrong-modulo territory: raw 3421126067 % bound is in-range only
  // because the threshold is 1294967296 and rejection sampling maps the
  // accepted range size to a multiple of bound). Pinned from the
  // reference algorithm on raw mt19937(42) output.
  std::mt19937 rng(42);
  const uint32_t expected[] = {
    1608637542u, 421126066u, 1083286875u, 143890025u, 348747334u, 2571218620u
  };
  for (uint32_t want : expected) {
    CHECK(boundedBelow(rng, 3000000001u) == want);
  }
}

TEST_CASE("portable RNG: boundedBelow(1) is 0 and draws nothing") {
  std::mt19937 rng(42);
  CHECK(boundedBelow(rng, 1) == 0);
  CHECK(boundedBelow(rng, 100) == 42); // stream position unchanged
}

TEST_CASE("portable RNG: boundedRange stays in range") {
  std::mt19937 rng(7);
  for (int i = 0; i < 1000; ++i) {
    int v = boundedRange(rng, 1, 9);
    CHECK(v >= 1);
    CHECK(v <= 9);
  }
  CHECK(boundedRange(rng, 5, 5) == 5);
}

TEST_CASE("portable RNG: weightedPick degenerate inputs are safe") {
  std::mt19937 rng(42);
  std::vector<std::pair<std::string, int>> empty;
  CHECK(weightedPick<std::string>(empty, rng).empty());
  std::vector<std::pair<std::string, int>> zero = {{"a", 0}, {"b", 0}};
  CHECK(weightedPick<std::string>(zero, rng) == "a");
  std::vector<std::pair<std::string, int>> negative = {{"a", -5}, {"b", 10}};
  CHECK(weightedPick<std::string>(negative, rng) == "b");
}

TEST_CASE("portable RNG: shufflePortable is deterministic and preserves elements") {
  std::vector<int> a = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
  std::vector<int> b = a;
  std::mt19937 rngA(42);
  std::mt19937 rngB(42);
  shufflePortable(a, rngA);
  shufflePortable(b, rngB);
  CHECK(a == b);
  std::vector<int> sorted = a;
  std::sort(sorted.begin(), sorted.end());
  CHECK(sorted == std::vector<int>({0, 1, 2, 3, 4, 5, 6, 7, 8, 9}));

  // Golden permutation for seed 42 (pins Fisher-Yates direction/bounds):
  std::vector<int> goldenBase = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
  std::mt19937 goldenRng(42);
  shufflePortable(goldenBase, goldenRng);
  CHECK(goldenBase == std::vector<int>({1, 3, 9, 7, 6, 0, 8, 4, 5, 2}));
}

TEST_CASE("portable RNG: purpose-split streams are independent and reproducible") {
  auto board1 = deriveStream(42, "board");
  auto board2 = deriveStream(42, "board");
  auto effects = deriveStream(42, "effects");
  CHECK(board1() == board2());
  std::mt19937 boardFresh = deriveStream(42, "board");
  std::mt19937 effectsFresh = deriveStream(42, "effects");
  CHECK(boardFresh() != effectsFresh());
  CHECK(deriveStreamSeed(42, "board") == 1775566022u);
  CHECK(deriveStreamSeed(42, "effects") == 2633675408u);
  CHECK(deriveStreamSeed(42, "bot") == 4233464063u);
  CHECK(deriveStreamSeed(7, "board") == 501432509u);
  CHECK(kRngStreamsVersion >= 1);
}

TEST_CASE("snapshot/restore round-trips state and RNG stream") {
  GameState state = makeTwoRowState();
  state.board[0][1] = placed(Card{"", CardType::Heal, 3, "", "", 0, 0, 0, 0});
  std::mt19937 rng(42);
  (void)boundedBelow(rng, 1000);

  StateSnapshot snapshot = captureSnapshot(state, rng);
  uint64_t fingerprint = boardFingerprint(state);
  std::vector<uint32_t> firstDraws;
  for (int i = 0; i < 5; ++i) {
    firstDraws.push_back(boundedBelow(rng, 100000));
  }

  // Mutate then restore.
  state.board[0][1].consumed = true;
  state.player.health.current = 1;
  restoreSnapshot(snapshot, state, rng);
  CHECK(boardFingerprint(state) == fingerprint);
  CHECK(state.player.health.current == 10);
  CHECK_FALSE(state.board[0][1].consumed);
  for (uint32_t want : firstDraws) {
    CHECK(boundedBelow(rng, 100000) == want);
  }
}

TEST_CASE("trace capture does not consume RNG") {
  GameState state = makeTwoRowState();
  std::mt19937 rng(42);
  std::mt19937 control = rng;
  PlayerSummary summary = summarizePlayer(state);
  (void)boardFingerprint(state);
  (void)legalColumns(state);
  (void)summary;
  CHECK(boundedBelow(rng, 100000) == boundedBelow(control, 100000));
}

TEST_CASE("turn trace records before/after and effect") {
  GameState state = makeTwoRowState();
  state.board[0][1] = placed(Card{"", CardType::Heal, 4, "", "", 0, 0, 0, 0});
  state.player.health.current = 5;
  std::mt19937 rng(42);

  PlayerSummary before = summarizePlayer(state);
  Card played = state.board[0][1].card;
  CardEffect effect = playCard(state, 0, 1, rng);
  TurnTrace trace = makeTurnTrace(before, 0, 1, played, effect, state);

  CHECK(trace.before.hp == 5);
  CHECK(trace.after.hp == 9);
  CHECK(trace.effect.healed == 4);
  CHECK(trace.row == 0);
  CHECK(trace.col == 1);
  CHECK(trace.boardFingerprintAfter == boardFingerprint(state));
}

TEST_CASE("enriched CardEffect carries combat breakdown") {
  PlayerState player{};
  player.health = {10, 10};
  player.shield = {3};
  player.gold = {0};
  std::vector<Card> items;
  Card monster{"", CardType::Monster, 5, "", "", 0, 0, 0, 0};
  CardEffect effect = resolveMonster(monster, player, items);
  CHECK(effect.hpDamage == 2);
  CHECK(effect.damage == 2);
  CHECK(effect.shieldAbsorbed == 3);
  CHECK(effect.shieldRemaining == 0);
  CHECK(player.health.current == 8);
  CHECK(player.shield.value == 0);
}

TEST_CASE("active LevelConfig reaches spawnLoot through playCard") {
  GameState state = makeTwoRowState();
  state.board[0][1] = placed(Card{"", CardType::Heal, 1, "", "", 0, 0, 0, 0});
  state.board[1][1] = placed(Card{"", CardType::Monster, 2, "", "", 0, 0, 0, 0});
  LevelConfig overrideCfg{};
  overrideCfg.rows = 15;
  overrideCfg.cardsPerRow = {10, 15, 75};
  overrideCfg.monsterRate = 0; // loot can never be a monster
  overrideCfg.shieldRate = 33;
  overrideCfg.healRate = 33;
  overrideCfg.goldRate = 33;
  overrideCfg.itemRate = 1;
  overrideCfg.monsterValues = {5};

  for (uint32_t seed = 0; seed < 50; ++seed) {
    GameState trial = makeTwoRowState();
    trial.board[0][1] = placed(Card{"", CardType::Heal, 1, "", "", 0, 0, 0, 0});
    trial.board[1][1] = placed(Card{"", CardType::Monster, 2, "", "", 0, 0, 0, 0});
    std::mt19937 trialRng(seed);
    CardEffect trialEffect = playCard(trial, 0, 1, trialRng, overrideCfg);
    REQUIRE(trialEffect.monsterAttacked);
    CHECK(trial.board[1][1].card.cardType != CardType::Monster);
  }

  // Chest configs (monsterRate 0) threaded through playCard never spawn
  // monster loot — this pins the intentional T039 behavior change where
  // chest loot now comes from the chest config, not the level config.
  LevelConfig chestCfg = logic::getChestConfig("chest", 1);
  for (uint32_t seed = 0; seed < 50; ++seed) {
    GameState trial = makeTwoRowState();
    trial.board[0][1] = placed(Card{"", CardType::Heal, 1, "", "", 0, 0, 0, 0});
    trial.board[1][1] = placed(Card{"", CardType::Monster, 2, "", "", 0, 0, 0, 0});
    std::mt19937 trialRng(seed);
    (void)playCard(trial, 0, 1, trialRng, chestCfg);
    CHECK(trial.board[1][1].card.cardType != CardType::Monster);
  }
}

TEST_CASE("board generation tolerates degenerate rows without UB") {
  for (int rows : {1, 2, 3}) {
    LevelConfig cfg = getLevelConfig(1);
    cfg.rows = rows;
    std::mt19937 rng(42);
    auto board = logic::generateBoard(cfg, 1, std::string(Cards::Forest), {}, false, rng);
    CHECK(static_cast<int>(board.slots.size()) == rows);
    if (rows >= 3) {
      CHECK(board.slots[static_cast<size_t>(rows - 2)][1].card.cardType == CardType::Monster);
    }
  }
  LevelConfig emptyCfg{};
  emptyCfg.rows = 0;
  std::mt19937 rng(42);
  auto empty = logic::generateBoard(emptyCfg, 1, "", {}, false, rng);
  CHECK(empty.slots.empty());
}

TEST_CASE("scenario: valid document parses, applies, and round-trips") {
  const char* doc = R"({
    "name": "boss-surrounded",
    "hero": "headless-knight",
    "level": 4,
    "seed": 42,
    "starting_items": ["monster-skull"],
    "player": {"health": 5, "shield": 2, "gold": 20},
    "board_mode": "generated-with-overrides",
    "level_config_overrides": {
      "rows": 15, "cards_per_row": [15, 20, 65],
      "monster_rate": 113, "shield_rate": 29, "heal_rate": 29,
      "gold_rate": 29, "item_rate": 1, "monster_values": [9, 10, 11]
    },
    "operations": [
      {"op": "set", "row": 0, "col": 1, "card": {"type": "monster", "value": 9}},
      {"op": "set", "row": 1, "col": 1, "card": {"type": "monster", "value": 11}},
      {"op": "consume", "row": 0, "col": 1},
      {"op": "clear", "row": 0, "col": 0},
      {"op": "addItem", "item": "monster-skull"},
      {"op": "removeItem", "item": "monster-skull"}
    ]
  })";
  Scenario scenario;
  ScenarioDiagnostics diagnostics;
  REQUIRE(parseScenario(doc, scenario, diagnostics, "test-scenario"));
  CHECK(scenario.name == "boss-surrounded");
  CHECK(scenario.level == 4);
  CHECK(scenario.hasSeed);
  CHECK(scenario.seed == 42);
  CHECK(scenario.playerHealth == 5);
  REQUIRE(scenario.levelConfigOverrides.has_value());
  CHECK(scenario.levelConfigOverrides->monsterRate == 113);
  CHECK(scenario.operations.size() == 6);

  GameState state = makeTwoRowState();
  ScenarioDiagnostics applyDiagnostics;
  REQUIRE(applyScenarioOperations(scenario, state, applyDiagnostics));
  CHECK(state.board[0][1].card.cardType == CardType::Monster);
  CHECK(state.board[0][1].card.value == 9);
  CHECK(state.board[0][1].consumed);
  CHECK(isEmptySlot(state.board[0][0]));

  Scenario roundTripped;
  ScenarioDiagnostics rtDiagnostics;
  REQUIRE(parseScenario(scenarioToJson(scenario), roundTripped, rtDiagnostics, "round-trip"));
  CHECK(roundTripped.operations.size() == scenario.operations.size());
  CHECK(roundTripped.seed == scenario.seed);
  CHECK(roundTripped.level == scenario.level);
  CHECK(roundTripped.playerHealth == scenario.playerHealth);
  CHECK(roundTripped.playerShield == scenario.playerShield);
  CHECK(roundTripped.playerGold == scenario.playerGold);
  CHECK(roundTripped.startingItems == scenario.startingItems);
  REQUIRE(roundTripped.levelConfigOverrides.has_value());
  CHECK(roundTripped.levelConfigOverrides->monsterValues == std::vector<int>({9, 10, 11}));
  CHECK(roundTripped.levelConfigOverrides->cardsPerRow == std::array<int, 3>({15, 20, 65}));
  REQUIRE(roundTripped.operations.size() >= 2);
  CHECK(roundTripped.operations[1].card.value == 11);
  CHECK(roundTripped.hasStartingItems);
}

TEST_CASE("scenario: invalid documents fail with diagnostics") {
  Scenario scenario;
  ScenarioDiagnostics diagnostics;

  CHECK_FALSE(parseScenario("{not json", scenario, diagnostics, "bad"));
  CHECK_FALSE(diagnostics.errors.empty());

  const char* badType = R"({"level": 1, "operations": [
    {"op": "set", "row": 0, "col": 0, "card": {"type": "dragon", "value": 1}}]})";
  diagnostics = ScenarioDiagnostics{};
  CHECK_FALSE(parseScenario(badType, scenario, diagnostics, "badtype"));

  const char* badLevel = R"({"level": 99})";
  diagnostics = ScenarioDiagnostics{};
  CHECK_FALSE(parseScenario(badLevel, scenario, diagnostics, "badlevel"));

  const char* badOp = R"({"level": 1, "operations": [{"op": "explode", "row": 0, "col": 0}]})";
  diagnostics = ScenarioDiagnostics{};
  CHECK_FALSE(parseScenario(badOp, scenario, diagnostics, "badop"));

  diagnostics = ScenarioDiagnostics{};
  CHECK_FALSE(parseScenario(R"({"level": 1, "seed": -5})", scenario, diagnostics, "negseed"));

  diagnostics = ScenarioDiagnostics{};
  CHECK_FALSE(parseScenario(
    R"({"level": 1, "operations": [{"op": "clear"}]})", scenario, diagnostics, "missingrowcol"
  ));

  diagnostics = ScenarioDiagnostics{};
  CHECK_FALSE(
    parseScenario(R"({"level": 1, "player": {"health": -3}})", scenario, diagnostics, "negplayer")
  );

  // Only item_rate set: first-row and spawn-loot subsets are degenerate.
  diagnostics = ScenarioDiagnostics{};
  CHECK_FALSE(parseScenario(
    R"({"level": 1, "level_config_overrides": {"item_rate": 1}})",
    scenario,
    diagnostics,
    "subsetloot"
  ));

  // Full-range uint32 seed parses (not an int-range rejection):
  Scenario seedScenario;
  diagnostics = ScenarioDiagnostics{};
  REQUIRE(
    parseScenario(R"({"level": 1, "seed": 4000000000})", seedScenario, diagnostics, "bigseed")
  );
  CHECK(seedScenario.seed == 4000000000u);
}

TEST_CASE("scenario: out-of-range operation fails at apply time") {
  Scenario scenario;
  scenario.operations.push_back(
    ScenarioOp{"set", 99, 0, Card{"", CardType::Monster, 1, "", "", 0, 0, 0, 0}, ""}
  );
  GameState state = makeTwoRowState();
  ScenarioDiagnostics diagnostics;
  CHECK_FALSE(applyScenarioOperations(scenario, state, diagnostics));
  CHECK_FALSE(diagnostics.errors.empty());
}

TEST_CASE("strict loaders keep last-good data on malformed input") {
  data::CardRegistry cards;
  data::DataDiagnostics diagnostics;
  // Missing required sections / empty arrays are now strict errors:
  CHECK_FALSE(cards.loadFromJsonStrict("{\"shields\": []}", diagnostics, "inline"));
  CHECK_FALSE(cards.hasCard(CardType::Shield, 1));

  std::string good = data::readFile("assets/data/cards.json");
  REQUIRE(cards.loadFromJsonStrict(good, diagnostics, "assets/data/cards.json"));
  REQUIRE(cards.hasCard(CardType::Shield, 1));

  diagnostics = data::DataDiagnostics{};
  CHECK_FALSE(cards.loadFromJsonStrict("{malformed", diagnostics, "assets/data/cards.json"));
  CHECK_FALSE(diagnostics.errors.empty());
  CHECK(cards.hasCard(CardType::Shield, 1)); // last-good preserved
}

TEST_CASE("strict loaders reject wrong field types with JSON paths") {
  data::ItemRegistry items;
  data::DataDiagnostics diagnostics;
  const char* doc = R"([{"slug": "x", "name": "X", "allow_multiple": "yes",
    "sprite": {"x": 0, "y": 0, "w": 1, "h": 1}}])";
  CHECK_FALSE(items.loadFromJsonStrict(doc, diagnostics, "assets/data/items.json"));
  bool sawPath = false;
  for (const auto& e : diagnostics.errors) {
    if (e.find("allow_multiple") != std::string::npos) {
      sawPath = true;
    }
  }
  CHECK(sawPath);
}

TEST_CASE("legacy object monster_values warns and uses sorted keys") {
  data::LevelRegistry levels;
  data::DataDiagnostics diagnostics;
  const char* doc = R"([{"rows": 15, "monster_rate": 100, "shield_rate": 33,
    "heal_rate": 33, "gold_rate": 33, "item_rate": 1,
    "nb_cards_by_row": {"1": 10, "2": 15, "3": 75},
    "monster_values": {"3": 10, "1": 10, "2": 10}}])";
  REQUIRE(levels.loadFromJsonStrict(doc, diagnostics, "assets/data/levels.json"));
  CHECK(levels.getLevel(1).monsterValues == std::vector<int>({1, 2, 3}));
  CHECK_FALSE(diagnostics.warnings.empty());
}

TEST_CASE("board generation is seed-reproducible with portable RNG") {
  LevelConfig cfg = getLevelConfig(1);
  std::mt19937 rngA(42);
  std::mt19937 rngB(42);
  auto a = generateBoard(cfg, 1, std::string(Cards::Forest), {}, false, rngA);
  auto b = generateBoard(cfg, 1, std::string(Cards::Forest), {}, false, rngB);
  GameState stateA = makeTwoRowState();
  GameState stateB = makeTwoRowState();
  stateA.board = a.slots;
  stateB.board = b.slots;
  CHECK(boardFingerprint(stateA) == boardFingerprint(stateB));
}
