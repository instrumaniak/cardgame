// src/screens/game_screen.h — Game screen: full gameplay loop orchestrator
#pragma once

#include "core/components.h"
#include "core/entities.h"
#include "core/screen.h"
#include "core/types.h"
#include "data/game_data.h"

#include <random>
#include <string>
#include <vector>

#ifdef CARDGAME_DEBUG_TOOLS
#include "debug/trace_writer.h"
#include "logic/scenario.h"
#include "logic/trace.h"
#endif

namespace game {

#ifdef CARDGAME_DEBUG_TOOLS
// Read-only animation/inspection snapshot for the debug HUD (T039).
struct DebugAnimationInfo {
  bool dragging = false;
  bool snapping = false;
  bool cardDying = false;
  bool monsterAttacking = false;
  bool delaying = false;
  int hoveredCol = -1;
  bool hoverValid = false;
  int dyingRow = -1;
  int dyingCol = -1;
  int attackingRow = -1;
  int attackingCol = -1;
  float delayTimer = 0.0f;
  float snapTimer = 0.0f;
  float deathTimer = 0.0f;
  float attackTimer = 0.0f;
  size_t effectCount = 0;
  Vector2 dragPosition = {0, 0};
};
#endif // CARDGAME_DEBUG_TOOLS

class GameScreen : public Screen {
  GameState _game;
  Hero _hero;
  Account _account;
  std::mt19937 _rng;
  float _delayTimer = 0.0f;
  bool _isDelaying = false;
  data::AllRegistries _regs;
  LevelConfig _activeConfig{};
  bool _hasActiveConfig = false;

#ifdef CARDGAME_DEBUG_TOOLS
  // NOTE: this member makes GameScreen's layout depend on
  // CARDGAME_DEBUG_TOOLS. Only TUs in the cardgame/main target and lab
  // builds may include this header's debug surface; tests/sim do not.
  logic::TurnTrace _lastTrace;
  bool _hasLastTrace = false;
  bool _debugRevealHidden = false;
  bool _debugInputCaptured = false;
  data::DataDiagnostics _reloadDiagnostics;
  debug::TraceWriter _traceWriter;
  uint32_t _runSeed = 0;
  bool _hasRunSeed = false;
  // Defers the first board_generated trace event until run_start is written.
  bool _deferBoardTrace = false;
  bool _pendingBoardTrace = false;
  int _pendingBoardLevel = 0;
  std::string _pendingBoardBiome;
  bool _pendingBoardInChest = false;
  std::string _pendingBoardChestType;
  uint64_t _pendingBoardFingerprint = 0;
  int _pendingPlacedCount = 0;
  int _pendingMonsterCount = 0;
#endif

  // Drag-and-drop state
  bool _dragging = false;
  Vector2 _dragOffset = {0, 0};
  Vector2 _dragPosition = {0, 0};
  int _hoveredCol = -1;
  bool _hoverValid = false;

  // Snap animation
  bool _snapping = false;
  Vector2 _snapStart = {0, 0};
  Vector2 _snapEnd = {0, 0};
  float _snapTimer = 0.0f;
  static constexpr float SNAP_DURATION = 0.2f;

  // Card death animation
  bool _cardDying = false;
  int _dyingRow = -1;
  int _dyingCol = -1;
  Card _dyingCard;
  float _deathTimer = 0.0f;
  static constexpr float DEATH_DURATION = 0.55f;

  // Monster attack animation
  bool _monsterAttacking = false;
  int _attackingRow = -1;
  int _attackingCol = -1;
  Card _attackingCard;
  float _attackTimer = 0.0f;
  static constexpr float ATTACK_DURATION = 0.96f;
  static constexpr float ATTACK_DELAY = 0.75f;

public:
  ScreenID id() const override;
  void onEnter() override;
  void onExit() override;
  void update(float dt) override;
  void draw() override;

  void setSelectedHero(const Hero& hero);

#ifdef CARDGAME_DEBUG_TOOLS
  // --- T039 explicit inspection/mutation APIs (no render-layer mutation) ---
  // Compiled only into lab builds (see CMakeLists tools block); shipping
  // desktop/Android binaries contain none of these symbols.
  const GameState& debugState() const {
    return _game;
  }
  const LevelConfig& debugActiveLevelConfig() const {
    return _activeConfig;
  }
  const data::AllRegistries& debugRegistries() const {
    return _regs;
  }
  const logic::TurnTrace* debugLastTrace() const {
    return _hasLastTrace ? &_lastTrace : nullptr;
  }
  const data::DataDiagnostics& debugReloadDiagnostics() const {
    return _reloadDiagnostics;
  }
  int debugScore() const;
  std::mt19937 debugRngCopy() const {
    return _rng;
  }
  DebugAnimationInfo debugAnimationInfo() const;

  StateSnapshot debugSnapshot() const;
  bool debugRestore(const StateSnapshot& snapshot);
  bool debugInjectCard(int row, int col, const Card& card);
  bool debugClearCard(int row, int col);
  bool debugConsumeCard(int row, int col);
  bool debugAddItem(const std::string& slug);
  bool debugRemoveItem(const std::string& slug);
  bool debugSetPlayer(int health, int shield, int gold);
  void debugRegenerate(uint32_t seed);
  bool debugApplyScenario(const logic::Scenario& scenario, logic::ScenarioDiagnostics& diagnostics);
  // Strict validated reload: keeps last-good registries on failure and
  // re-enriches (never regenerates) only on success. Account save untouched.
  bool debugReloadData();
  logic::Scenario debugExportScenario() const;

  void setRevealHidden(bool reveal) {
    _debugRevealHidden = reveal;
  }
  bool revealHidden() const {
    return _debugRevealHidden;
  }
  void setDebugInputCaptured(bool captured) {
    _debugInputCaptured = captured;
  }
  // Clears drag/snap/death/attack/hover/trace transient state (used by
  // snapshot restore, regenerate, scenario apply, and panel capture).
  void debugResetTransientState();
#endif // CARDGAME_DEBUG_TOOLS

private:
  void initGameState();
  void generateBoard();
  void generateBoardWithConfig(const LevelConfig& config);
  void handleDragStart(Vector2 mousePos);
  void handleDragMove(Vector2 mousePos);
  void handleDragEnd(Vector2 mousePos);
  void updateDelay(float dt);
  void updateSnap(float dt);
  void updateDeath(float dt);
  void updateAttack(float dt);
  int calculateScore() const;
  float heroBoardX() const;
  float heroBoardY() const;
};

} // namespace game
