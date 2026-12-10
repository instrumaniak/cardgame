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
  std::string phase = "Idle";
  float phaseTimer = 0.0f;
  bool dealing = false;
  bool bannerVisible = false;
};
#endif // CARDGAME_DEBUG_TOOLS

class GameScreen : public Screen {
  GameState _game;
  Hero _hero;
  Account _account;
  std::mt19937 _rng;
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

  // Turn choreography (T044): one phase machine replaces the old
  // snap/death/delay timers. Logic (playCard) still resolves
  // synchronously at drop; phases only drive presentation using
  // pre-play captures. Durations mirror the web timeouts/keyframes:
  // snap+die overlap (0.5s/0.55s), bubble 0.75s, lunge 0.96s after
  // the 0.75s bubble, loot pop (0.5s delay + 0.25s) overlapping the
  // 0.5s row scroll, input ready at scroll end.
  enum class TurnPhase {
    Idle,
    SnapToSlot,
    MonsterWait,
    MonsterLunge,
    LootWait,
    ScrollDown,
    SnapBack,
    EndedHold
  };
  TurnPhase _phase = TurnPhase::Idle;
  float _phaseTimer = 0.0f;
  static constexpr float SNAP_DURATION = 0.5f;
  static constexpr float DIE_DURATION = 0.55f;
  static constexpr float MONSTER_WAIT_DURATION = 0.25f; // to 0.75s from drop
  static constexpr float MONSTER_LUNGE_DURATION = 0.96f;
  static constexpr float LOOT_WAIT_DURATION = 0.5f;
  static constexpr float LOOT_DELAY = 0.5f;
  static constexpr float LOOT_POP_DURATION = 0.25f;
  static constexpr float SCROLL_DURATION = 0.5f;
  static constexpr float SNAPBACK_DURATION = 0.5f;
  static constexpr float END_HOLD_DURATION = 1.0f;
  static constexpr float BUBBLE_DURATION = 0.75f;

  Vector2 _heroAnimFrom = {0, 0}; // drag position at release
  Vector2 _heroSlotPos = {0, 0};  // played slot centre
  int _playedRow = -1;
  int _playedCol = -1;
  bool _turnMonsterAttacked = false;
  bool _chestExitTurn = false;

  // Pre-play snapshot rendered through the turn (board/items/row);
  // live state takes over at scroll end (positions coincide).
  std::vector<std::vector<CardSlot>> _snapshotBoard;
  std::vector<Card> _snapshotItems;
  int _snapshotRow = 0;
  bool _hasSnapshot = false;

  // Captured card overlays
  Card _dyingCard;
  bool _dyingActive = false;
  float _dieTimer = 0.0f;
  Card _attackingCard;
  bool _hasAttacking = false;
  float _bubbleTimer = 0.0f;
  Card _lootCard;
  bool _hasLoot = false;
  bool _lootArmed = false; // timer runs only after the lunge lands
  float _lootTimer = 0.0f;
  int _lootRow = -1;
  int _lootCol = -1;

  // HP/shield display deferral + feedback (T044): when a passive
  // monster attacks, the readout keeps the played-card-only values
  // until the lunge lands, then snaps to live with hit feedback.
  bool _deferDisplay = false;
  int _displayHp = 0;
  int _displayShield = 0;
  float _loseLifeTimer = 10.0f;
  float _loseShieldTimer = 10.0f;
  float _gainLifeTimer = 10.0f;
  float _gainShieldTimer = 10.0f;
  static constexpr float LOSE_FEEDBACK_WINDOW = 0.96f;
  static constexpr float HIT_STRIP_DURATION = 0.24f;
  static constexpr float HIT_BOUNCE_DURATION = 0.25f;
  static constexpr float GAIN_FEEDBACK_WINDOW = 0.7f;

  // Deal-in cascade + level banner (T044, web init_draw/title):
  // banner locks input for 1.5s; cards cascade over ~1.45s.
  bool _dealActive = false;
  float _dealTimer = 0.0f;
  int _dealSoundIndex = 0;
  bool _bannerActive = false;
  float _bannerTimer = 0.0f;
  std::string _bannerText;
  static constexpr float BANNER_LOCK_DURATION = 1.5f;
  static constexpr float BANNER_TOTAL_DURATION = 2.0f;
  static constexpr float DEAL_SOUND_INTERVAL = 0.12f;

  bool _endSwitched = false;

  // Gold-coin fly-to-HUD (T044 slice 5; web .gold-animation).
  struct CoinAnim {
    Vector2 from = {0, 0};
    Vector2 to = {0, 0};
    float timer = 0.0f;
    float delay = 0.0f;
  };
  std::vector<CoinAnim> _coins;
  static constexpr float COIN_FLY_DURATION = 0.5f;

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
  std::string debugPhaseName() const;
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
  int computeDropTarget() const; // best valid col by overlap, or -1
  void updatePhase(float dt);
  void finishTurnToIdle();
  void updatePresentationTimers(float dt);
  void triggerFeedback(int oldHp, int oldShield, int newHp, int newShield);
  void startDealIn(const std::string& bannerText);
  bool inputLocked() const;
  float rowScrollOffset() const;
  float dealTimeForDraw() const;
  Vector2 heroDisplayCenter(float& scaleOut) const;
  std::string bannerTitleForBoard() const;
  int calculateScore() const;
  float heroBoardX() const;
  float heroBoardY() const;
};

} // namespace game
