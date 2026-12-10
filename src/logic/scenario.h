// src/logic/scenario.h — Deterministic scenario parsing/validation/application
// Pure game logic layer: no raylib includes. File I/O stays in callers; this
// layer parses and validates strings and applies operations to GameState.
#pragma once

#include "core/entities.h"
#include "core/types.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace game::logic {

struct ScenarioDiagnostics {
  std::vector<std::string> errors;
  std::vector<std::string> warnings;
  bool ok() const {
    return errors.empty();
  }
  void addError(const std::string& message) {
    errors.push_back(message);
  }
  void addWarning(const std::string& message) {
    warnings.push_back(message);
  }
};

// One board operation. `card` is only meaningful for set/replace; `itemSlug`
// only for addItem/removeItem. Operations run after generateBoard+enrichBoard.
struct ScenarioOp {
  std::string op; // set | clear | consume | replace | addItem | removeItem
  int row = -1;
  int col = -1;
  Card card{"", CardType::Monster, 0, "", "", 0, 0, 0, 0, ""};
  std::string itemSlug;
};

struct Scenario {
  std::string name;
  std::string heroSlug;
  int level = 1;
  bool hasSeed = false;
  uint32_t seed = 0;
  // Presence matters: an explicit empty list means "empty inventory",
  // while absent means "leave inventory unchanged" at apply time.
  bool hasStartingItems = false;
  std::vector<std::string> startingItems;
  // Optional player overrides (-1 sentinel = leave unchanged).
  int playerHealth = -1;
  int playerShield = -1;
  int playerGold = -1;
  std::string biome;
  bool inChest = false;
  std::string chestType;
  // boardMode: generated | generated-with-overrides | scripted
  std::string boardMode = "generated";
  std::optional<LevelConfig> levelConfigOverrides;
  std::vector<ScenarioOp> operations;
};

// Strict no-throw parse: unknown card types, out-of-range levels, wrong JSON
// types, and unknown board modes are errors with JSON-path diagnostics.
// Returns true only when `out` was fully populated from a valid document.
bool parseScenario(
  const std::string& jsonStr,
  Scenario& out,
  ScenarioDiagnostics& diagnostics,
  const std::string& sourceName
);

// Serializes with the same field names parseScenario accepts (round-trip).
std::string scenarioToJson(const Scenario& scenario);

// Applies board operations and item operations to an existing state.
// Player/hero/level/seed application is the caller's job (it owns
// registries and board generation). Returns false on the first invalid op,
// with diagnostics naming the operation index and reason. NOTE: pure-logic
// addItem produces provisional unenriched cards (slug only, CardType::Item,
// no allowMultiple policy) — registry-owning callers (GameScreen) resolve
// item ops through their registry instead. Pure apply is non-atomic:
// earlier ops stay applied when a later op fails.
bool applyScenarioOperations(
  const Scenario& scenario, GameState& state, ScenarioDiagnostics& diagnostics
);

// Strict card-type names shared by scenario JSON and diagnostics.
std::optional<CardType> cardTypeFromScenarioString(const std::string& text);
std::string cardTypeToScenarioString(CardType type);

} // namespace game::logic
