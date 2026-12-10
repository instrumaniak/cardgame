// src/logic/turn_flow.h — Turn sequence orchestrator
// Pure game logic layer: no raylib includes, no I/O
#pragma once

#include "core/entities.h"
#include "core/types.h"

#include <random>

namespace game::logic {

// Main card interaction entry point.
// Validates the drop, resolves the card effect, handles special types
// (biome/place/end), applies carrot, caps/clamps stats.
// Returns the CardEffect (check soundEffect to play SFX).
// soundEffect is Sfx::None if the drop was invalid.
// NOTE: this convenience overload derives the compiled getLevelConfig and
// ignores chest/registry/scenario configs. GameScreen and the simulator
// call the active-config overload below; tests use this one deliberately.
CardEffect playCard(GameState& gameState, int row, int col, std::mt19937& rng);

// Active-config variant (T039): passive-monster replacement loot is spawned
// from activeConfig, so registry/scenario/simulator overrides apply to
// spawnLoot instead of silently re-deriving getLevelConfig(currentLevel).
CardEffect playCard(
  GameState& gameState, int row, int col, std::mt19937& rng, const LevelConfig& activeConfig
);

// Check for passive monster attack from the row below.
// Applies damage, ring-of-courage, spawns loot to replace the monster.
// Sets status to MonsterAttack if a monster was found.
// Returns true only when a monster attack actually occurred.
bool checkMonsterPlay(GameState& gameState, std::mt19937& rng);

// Active-config variant: replacement loot uses activeConfig for spawnLoot.
bool checkMonsterPlay(GameState& gameState, std::mt19937& rng, const LevelConfig& activeConfig);

// Advance to next turn after card resolution.
// Checks for death (athelas saves once), advances the row, sets status to Ready.
void nextTurn(GameState& gameState);

// Handle hero death — sets status to Lose.
// Returns the gold reward (hero.gold / 2) to be added to the account.
int die(GameState& gameState);

} // namespace game::logic
