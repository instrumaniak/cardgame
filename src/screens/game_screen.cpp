// src/screens/game_screen.cpp — Game screen implementation
#include "screens/game_screen.h"

#include "anim/easing.h"
#include "core/colors.h"
#include "core/constants.h"
#include "core/persistence.h"
#include "core/res_keys.h"
#include "core/sfx.h"
#include "core/slugs.h"
#include "core/sprite_rects.h"
#include "core/typography.h"
#include "input/input.h"
#include "logic/account.h"
#include "logic/board_gen.h"
#include "logic/combat.h"
#include "logic/items.h"
#include "logic/level_config.h"
#include "logic/turn_flow.h"
#include "raylib.h"
#include "render/board_draw.h"
#include "render/card_draw.h"
#ifdef CARDGAME_DEBUG_TOOLS
#include "render/debug_draw.h"
#endif
#include "render/hero_draw.h"
#include "render/hero_panel.h"
#include "render/hud_draw.h"
#include "render/map_draw.h"
#include "screens/lose_screen.h"
#include "screens/win_screen.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#ifdef CARDGAME_DEBUG_TOOLS
#include <fstream>
#include <sstream>
#endif

namespace game {

namespace {

constexpr float CLICK_PAD = 4.0f;
constexpr float INVENTORY_STRIP_X = 8.0f;
constexpr float INVENTORY_STRIP_Y =
  static_cast<float>(BOARD_HERO_TOP + BOARD_CARD_HEIGHT) + 12.0f; // below hero, in strip
constexpr int MAX_LEVEL = 6;

} // anonymous namespace

ScreenID GameScreen::id() const {
  return ScreenID::Game;
}

void GameScreen::setSelectedHero(const Hero& hero) {
  _hero = hero;
}

void GameScreen::onEnter() {
  _account = loadOrCreateAccount();

  _regs = data::loadAllRegistries();
  // Surface strict-loader diagnostics instead of failing silently (T039).
  for (const auto& error : _regs.diagnostics.errors) {
    TraceLog(LOG_WARNING, "DATA: %s", error.c_str());
  }
  for (const auto& warning : _regs.diagnostics.warnings) {
    TraceLog(LOG_WARNING, "DATA: %s", warning.c_str());
  }

#ifdef CARDGAME_DEBUG_TOOLS
  {
    const char* tracePath = std::getenv("CARDGAME_TRACE_FILE");
    _traceWriter.open(tracePath ? tracePath : "build/debug/trace.jsonl");
    if (!_traceWriter.isOpen()) {
      TraceLog(LOG_WARNING, "LAB: trace file unavailable at %s", _traceWriter.path().c_str());
    } else {
      for (const auto& error : _regs.diagnostics.errors) {
        _traceWriter.writeWarning(error);
      }
    }
    _deferBoardTrace = true;
    _pendingBoardTrace = false;
  }
#endif

  _dragging = false;
  _phase = TurnPhase::Idle;
  _phaseTimer = 0.0f;
  _hasSnapshot = false;
  _dyingActive = false;
  _hasAttacking = false;
  _hasLoot = false;
  _lootArmed = false;
  _deferDisplay = false;
  _endSwitched = false;
  _coins.clear();
  _loseLifeTimer = _loseShieldTimer = _gainLifeTimer = _gainShieldTimer = 10.0f;

  initGameState();
  _displayHp = _game.player.health.current;
  _displayShield = _game.player.shield.value;

#ifdef CARDGAME_DEBUG_TOOLS
  _deferBoardTrace = false;
  if (_traceWriter.isOpen()) {
    _traceWriter.writeRunStart(
      _game.player.heroSlug,
      _game.currentLevel,
      _runSeed,
      _hasRunSeed,
      logic::boardFingerprint(_game)
    );
    if (_pendingBoardTrace) {
      _traceWriter.writeBoardGenerated(
        _pendingBoardLevel,
        _pendingBoardBiome,
        _pendingBoardInChest,
        _pendingBoardChestType,
        _pendingBoardFingerprint,
        _pendingPlacedCount,
        _pendingMonsterCount
      );
      _pendingBoardTrace = false;
    }
  }
  // Optional scenario import: CARDGAME_SCENARIO_FILE points at scenario
  // JSON (e.g. an F7 state.json dump) applied atomically after init.
  if (const char* scenarioPath = std::getenv("CARDGAME_SCENARIO_FILE")) {
    std::ifstream in(scenarioPath);
    std::stringstream buffer;
    buffer << in.rdbuf();
    logic::Scenario scenario;
    logic::ScenarioDiagnostics scenarioDiagnostics;
    std::string source = scenarioPath;
    if (
      !in.is_open() || !logic::parseScenario(buffer.str(), scenario, scenarioDiagnostics, source) ||
      !debugApplyScenario(scenario, scenarioDiagnostics)
    ) {
      for (const auto& error : scenarioDiagnostics.errors) {
        TraceLog(LOG_WARNING, "LAB SCENARIO: %s", error.c_str());
        if (_traceWriter.isOpen()) {
          _traceWriter.writeWarning(error);
        }
      }
      if (scenarioDiagnostics.errors.empty()) {
        TraceLog(LOG_WARNING, "LAB SCENARIO: cannot open %s", scenarioPath);
      }
    } else {
      TraceLog(LOG_INFO, "LAB SCENARIO: applied %s", scenarioPath);
    }
  }
#endif
}

void GameScreen::onExit() {}

void GameScreen::initGameState() {
  _game = GameState{};

  // Comparison runs pin the RNG to a known value so captures are reproducible.
  // Normal play keeps the default seed and is unaffected. Test hooks are
  // desktop-only; they are never compiled into the Android library.
#if defined(CARDGAME_TEST_HOOKS) && !defined(PLATFORM_ANDROID)
  if (const char* seed = std::getenv("GAME_TEST_SEED")) {
    _rng.seed(static_cast<std::mt19937::result_type>(std::strtoul(seed, nullptr, 10)));
  }
#endif
#ifdef CARDGAME_DEBUG_TOOLS
  _hasRunSeed = false;
  _runSeed = 0;
  if (const char* seed = std::getenv("GAME_TEST_SEED")) {
    _hasRunSeed = true;
    _runSeed = static_cast<uint32_t>(std::strtoul(seed, nullptr, 10));
  }
#endif

  _game.player.heroSlug = _hero.slug;
  _game.player.health.max = logic::calcMaxHp(_game.player.inventory.items, _hero.lifeMax);
  _game.player.health.current = _game.player.health.max;
  _game.player.shield.value = _hero.shield;
  _game.player.gold.amount = 0;
  _game.player.athelasUsed = false;

  for (const auto& slug : _hero.startingItems) {
    Card item = _regs.items.getItem(slug);
    _game.player.inventory.items.push_back(item);
  }

  _game.currentLevel = 1;
#if defined(CARDGAME_TEST_HOOKS) && !defined(PLATFORM_ANDROID)
  if (const char* level = std::getenv("GAME_TEST_LEVEL")) {
    long requested = std::strtol(level, nullptr, 10);
    if (requested >= 1) {
      _game.currentLevel = static_cast<int>(std::min(requested, static_cast<long>(MAX_LEVEL)));
    }
  }
#endif
  _game.currentRow = 0;
  _game.currentCol = 1;
  _game.goldEarned = 0;
  _game.visitedBiomes.clear();
  _game.currentBiome = "";
  _game.inChest = false;
  _game.chestRowsRemaining = 0;
  _game.chestType = "";
  _game.effects.clear();

  _game.status = GameStatus::NotStarted;
  generateBoard();

  // Comparison runs can jump to an end state without a full play-through.
  // Numeric fields stay at a neutral fixture so both builds can match.
#if defined(CARDGAME_TEST_HOOKS) && !defined(PLATFORM_ANDROID)
  if (const char* status = std::getenv("GAME_TEST_STATUS")) {
    const std::string testStatus = status;
    if (testStatus == "win" || testStatus == "lose") {
      _game.status = testStatus == "win" ? GameStatus::Win : GameStatus::Lose;
    }
  }
#endif
}

void GameScreen::generateBoard() {
  LevelConfig config;
  if (_game.inChest) {
    config = logic::getChestConfig(_game.chestType, _game.currentLevel);
  } else if (_regs.levels.size() > 0) {
    // T039 wiring: levels.json drives production generation. Parity with the
    // former compiled table is gated by unit tests over all 6 levels.
    config = _regs.levels.toLevelConfig(_game.currentLevel);
  } else {
    config = logic::getLevelConfig(_game.currentLevel);
  }
  generateBoardWithConfig(config);
}

void GameScreen::generateBoardWithConfig(const LevelConfig& config) {
  _activeConfig = config;
  _hasActiveConfig = true;

  // T043: run-start biome is sampled + recorded once (web init_game);
  // the main board's exit choices come from the not-done biome groups.
  logic::ensureInitialBiome(_game, _rng);
  std::vector<std::string> exitChoices;
  if (!_game.inChest && _game.currentLevel < MAX_LEVEL) {
    exitChoices = logic::nextLevelBiomeChoices(_game.visitedBiomes, _rng);
  }
  auto result = logic::generateBoard(
    config, _game.currentLevel, _game.currentBiome, exitChoices, _game.inChest, _rng
  );

  _game.board = std::move(result.slots);
  _game.currentBiome = result.biome;
  _game.currentRow = 0;
  _game.currentCol = 1;

  data::enrichBoard(_game.board, _regs.cards, _regs.items, _game.currentBiome);

#ifdef CARDGAME_DEBUG_TOOLS
  if (_traceWriter.isOpen()) {
    int placedCount = 0;
    int monsterCount = 0;
    for (const auto& rowSlots : _game.board) {
      for (const auto& slot : rowSlots) {
        if (!isEmptySlot(slot)) {
          ++placedCount;
          if (slot.card.cardType == CardType::Monster) {
            ++monsterCount;
          }
        }
      }
    }
    if (_deferBoardTrace) {
      _pendingBoardTrace = true;
      _pendingBoardLevel = _game.currentLevel;
      _pendingBoardBiome = _game.currentBiome;
      _pendingBoardInChest = _game.inChest;
      _pendingBoardChestType = _game.chestType;
      _pendingBoardFingerprint = logic::boardFingerprint(_game);
      _pendingPlacedCount = placedCount;
      _pendingMonsterCount = monsterCount;
    } else {
      _traceWriter.writeBoardGenerated(
        _game.currentLevel,
        _game.currentBiome,
        _game.inChest,
        _game.chestType,
        logic::boardFingerprint(_game),
        placedCount,
        monsterCount
      );
    }
  }
#endif

  startDealIn(bannerTitleForBoard());

  if (_res) {
    playSfx(*_res, Sfx::DealCard);
  }
  _game.status = GameStatus::Ready;
}

float GameScreen::heroBoardX() const {
  return BOARD_X + _game.currentCol * (BOARD_CARD_WIDTH + BOARD_CARD_GAP);
}

float GameScreen::heroBoardY() const {
  return BOARD_HERO_TOP;
}

void GameScreen::update(float dt) {
  if (!_layout) {
    return;
  }

  _game.effects.erase(
    std::remove_if(
      _game.effects.begin(),
      _game.effects.end(),
      [](const VisualEffect& e) { return e.anim.isDone(); }
    ),
    _game.effects.end()
  );

  for (auto& effect : _game.effects) {
    effect.anim.update(dt);
  }

  updatePresentationTimers(dt);

  // Turn choreography (T044) blocks gameplay input and board
  // regeneration while it runs; falling through at phase end lets a
  // pending NotReady generation happen the same frame.
  if (_phase != TurnPhase::Idle) {
    updatePhase(dt);
    if (_phase != TurnPhase::Idle) {
      return;
    }
  }

  if (inputLocked()) {
    return; // deal-in banner lock (web screen-protection)
  }

  switch (_game.status) {
  case GameStatus::NotStarted:
    generateBoard();
    break;

  case GameStatus::NotReady:
    generateBoard();
    break;

  case GameStatus::Ready: {
    Vector2 mousePos = virtualMousePosition(*_layout);

    if (_dragging) {
      handleDragMove(mousePos);
      if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
        handleDragEnd(mousePos);
      }
    } else {
      if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        handleDragStart(mousePos);
      }
    }
    break;
  }

  case GameStatus::HeroDrop:
  case GameStatus::MonsterAttack:
    break;

  case GameStatus::Win:
  case GameStatus::Lose: {
    // Scenario/test-hook end states (organic plays enter EndedHold
    // from the drop): hold ~1s on the board (web end-game fade
    // delay) before switching; the switch itself happens in
    // updatePhase.
    _snapshotBoard = _game.board;
    _snapshotItems = _game.player.inventory.items;
    _snapshotRow = _game.currentRow;
    _hasSnapshot = true;
    _heroSlotPos = {
      heroBoardX() + static_cast<float>(BOARD_CARD_WIDTH) / 2.0f,
      heroBoardY() + static_cast<float>(BOARD_CARD_HEIGHT) / 2.0f
    };
    _phase = TurnPhase::EndedHold;
    _phaseTimer = 0.0f;
    _endSwitched = false;
    break;
  }
  }
}

// --- Turn choreography helpers (T044) ---------------------------------------

void GameScreen::triggerFeedback(int oldHp, int oldShield, int newHp, int newShield) {
  if (newHp < oldHp) {
    _loseLifeTimer = 0.0f;
  } else if (newHp > oldHp) {
    _gainLifeTimer = 0.0f;
  }
  if (newShield < oldShield) {
    _loseShieldTimer = 0.0f;
  } else if (newShield > oldShield) {
    _gainShieldTimer = 0.0f;
  }
}

void GameScreen::startDealIn(const std::string& bannerText) {
  _dealActive = true;
  _dealTimer = 0.0f;
  _dealSoundIndex = 0;
  _bannerActive = !bannerText.empty();
  _bannerTimer = 0.0f;
  _bannerText = bannerText;
}

std::string GameScreen::bannerTitleForBoard() const {
  if (_game.inChest) {
    if (_dyingCard.cardType == CardType::Place && !_dyingCard.name.empty()) {
      return _dyingCard.name;
    }
    return _game.chestType;
  }
  if (!_game.currentBiome.empty()) {
    const data::BiomeData biome = _regs.biomes.getBiome(_game.currentBiome);
    if (!biome.name.empty()) {
      return biome.name;
    }
    return _game.currentBiome;
  }
  return "";
}

bool GameScreen::inputLocked() const {
  return _dealActive && _dealTimer < BANNER_LOCK_DURATION;
}

float GameScreen::dealTimeForDraw() const {
  return _dealActive ? _dealTimer : -1.0f;
}

float GameScreen::rowScrollOffset() const {
  if (_phase != TurnPhase::ScrollDown) {
    return 0.0f;
  }
  // T045 correction: snapshot rows slide DOWN from their snap
  // positions (offset 0 -> +ROW_HEIGHT), ending exactly where the
  // live board draws them — no teleports at either boundary, and
  // the hero (same ease/distance in heroDisplayCenter) stays
  // locked over the played slot throughout.
  float t = std::min(_phaseTimer / SCROLL_DURATION, 1.0f);
  return static_cast<float>(BOARD_ROW_HEIGHT) * anim::easeOutQuart(t);
}

void GameScreen::updatePresentationTimers(float dt) {
  if (_dyingActive) {
    _dieTimer += dt;
    if (_dieTimer >= DIE_DURATION) {
      _dyingActive = false;
    }
  }
  if (_hasAttacking) {
    _bubbleTimer += dt;
  }
  if (_hasLoot && _lootArmed) {
    _lootTimer += dt;
  }
  _loseLifeTimer += dt;
  _loseShieldTimer += dt;
  _gainLifeTimer += dt;
  _gainShieldTimer += dt;

  for (auto& coin : _coins) {
    coin.timer += dt;
  }
  _coins.erase(
    std::remove_if(
      _coins.begin(),
      _coins.end(),
      [](const CoinAnim& coin) { return coin.timer >= coin.delay + COIN_FLY_DURATION; }
    ),
    _coins.end()
  );

  if (_dealActive) {
    _dealTimer += dt;
    // Web plays a deal-card sound per dealt card every 120ms.
    int placed = 0;
    for (const auto& rowSlots : _game.board) {
      for (const auto& slot : rowSlots) {
        if (!isEmptySlot(slot)) {
          ++placed;
        }
      }
    }
    int dueSounds = std::min(placed, static_cast<int>(_dealTimer / DEAL_SOUND_INTERVAL));
    while (_dealSoundIndex < dueSounds) {
      if (_res) {
        playSfx(*_res, Sfx::DealCard);
      }
      ++_dealSoundIndex;
    }
    if (_dealTimer > 2.0f) {
      _dealActive = false;
    }
  }
  if (_bannerActive) {
    _bannerTimer += dt;
    if (_bannerTimer >= BANNER_TOTAL_DURATION) {
      _bannerActive = false;
    }
  }

  if (!_deferDisplay) {
    _displayHp = _game.player.health.current;
    _displayShield = _game.player.shield.value;
  }
}

void GameScreen::finishTurnToIdle() {
  _phase = TurnPhase::Idle;
  _phaseTimer = 0.0f;
  _hasSnapshot = false;
  _snapshotBoard.clear();
  _snapshotItems.clear();
  _dyingActive = false;
  _hasAttacking = false;
  _hasLoot = false;
  _lootArmed = false;
  _turnMonsterAttacked = false;
  _chestExitTurn = false;
  _playedRow = -1;
  _playedCol = -1;
  _deferDisplay = false;
  _displayHp = _game.player.health.current;
  _displayShield = _game.player.shield.value;
}

void GameScreen::updatePhase(float dt) {
  _phaseTimer += dt;
  switch (_phase) {
  case TurnPhase::SnapToSlot:
    if (_phaseTimer < SNAP_DURATION) {
      return;
    }
    if (_game.status == GameStatus::NotReady) {
      // Level/chest board regenerates via update()'s switch; its
      // generateBoardWithConfig starts the deal-in + banner.
      finishTurnToIdle();
    } else if (_turnMonsterAttacked) {
      // Even when the passive hit is lethal (status Lose): play the
      // lunge + deferred damage first, then hold/scroll to the panel.
      _phase = TurnPhase::MonsterWait;
      _phaseTimer = 0.0f;
    } else if (_game.status == GameStatus::Win || _game.status == GameStatus::Lose) {
      _phase = TurnPhase::EndedHold;
      _phaseTimer = 0.0f;
    } else if (_chestExitTurn) {
      // Restored main board (already live): deal it back in under
      // the main-location banner (web leave_place + title watcher).
      startDealIn(bannerTitleForBoard());
      finishTurnToIdle();
    } else {
      _phase = TurnPhase::ScrollDown;
      _phaseTimer = 0.0f;
    }
    return;
  case TurnPhase::MonsterWait:
    if (_phaseTimer >= MONSTER_WAIT_DURATION) {
      _phase = TurnPhase::MonsterLunge;
      _phaseTimer = 0.0f;
    }
    return;
  case TurnPhase::MonsterLunge:
    if (_phaseTimer >= MONSTER_LUNGE_DURATION) {
      // The lunge lands: passive damage becomes visible now (web
      // EDIT_PLAYER_HERO at animation end), with hit feedback, and
      // the loot pop timer starts.
      triggerFeedback(
        _displayHp, _displayShield, _game.player.health.current, _game.player.shield.value
      );
      // Passive monster hit sound (pre-existing bug fix): logic discards
      // the passive resolveMonster effect inside checkMonsterPlay, so
      // its Hit soundEffect never reaches the playCard site above; play
      // it here, synced with the landing visual + deferred damage.
      playSfx(*_res, Sfx::Hit);
      _deferDisplay = false;
      _displayHp = _game.player.health.current;
      _displayShield = _game.player.shield.value;
      _lootArmed = true;
      _lootTimer = 0.0f;
      _phase = TurnPhase::LootWait;
      _phaseTimer = 0.0f;
    }
    return;
  case TurnPhase::LootWait:
    if (_phaseTimer >= LOOT_WAIT_DURATION) {
      _phase = TurnPhase::ScrollDown;
      _phaseTimer = 0.0f;
    }
    return;
  case TurnPhase::ScrollDown:
    if (_phaseTimer >= SCROLL_DURATION) {
      finishTurnToIdle();
    }
    return;
  case TurnPhase::SnapBack:
    if (_phaseTimer >= SNAPBACK_DURATION) {
      _phase = TurnPhase::Idle;
      _phaseTimer = 0.0f;
    }
    return;
  case TurnPhase::EndedHold:
    if (_phaseTimer >= END_HOLD_DURATION && !_endSwitched) {
      _endSwitched = true;
      if (_game.status == GameStatus::Win) {
        playSfx(*_res, Sfx::Win);
        auto* winScreen = static_cast<WinScreen*>(_screenManager->getScreen(ScreenID::Win));
        winScreen->setResult(_hero, _account, _game.goldEarned, calculateScore());
        _screenManager->switchTo(ScreenID::Win);
      } else {
        playSfx(*_res, Sfx::Lose);
        auto* loseScreen = static_cast<LoseScreen*>(_screenManager->getScreen(ScreenID::Lose));
        loseScreen->setResult(_hero, _account, _game.goldEarned, calculateScore());
        _screenManager->switchTo(ScreenID::Lose);
      }
    }
    return;
  case TurnPhase::Idle:
    return;
  }
}

Vector2 GameScreen::heroDisplayCenter(float& scaleOut) const {
  float restX = heroBoardX() + static_cast<float>(BOARD_CARD_WIDTH) / 2.0f;
  float restY = heroBoardY() + static_cast<float>(BOARD_CARD_HEIGHT) / 2.0f;
  switch (_phase) {
  case TurnPhase::Idle:
    if (_dragging) {
      scaleOut = HERO_DRAG_SCALE;
      return _dragPosition;
    }
    scaleOut = 1.0f;
    return {restX, restY};
  case TurnPhase::SnapToSlot: {
    float t = std::min(_phaseTimer / SNAP_DURATION, 1.0f);
    float e = anim::easeOutQuart(t);
    scaleOut = anim::lerp(HERO_DRAG_SCALE, 1.0f, e);
    return {
      anim::lerp(_heroAnimFrom.x, _heroSlotPos.x, e), anim::lerp(_heroAnimFrom.y, _heroSlotPos.y, e)
    };
  }
  case TurnPhase::SnapBack: {
    float t = std::min(_phaseTimer / SNAPBACK_DURATION, 1.0f);
    float e = anim::easeOutQuart(t);
    scaleOut = anim::lerp(HERO_DRAG_SCALE, 1.0f, e);
    return {anim::lerp(_heroAnimFrom.x, restX, e), anim::lerp(_heroAnimFrom.y, restY, e)};
  }
  case TurnPhase::ScrollDown: {
    float t = std::min(_phaseTimer / SCROLL_DURATION, 1.0f);
    float e = anim::easeOutQuart(t);
    scaleOut = 1.0f;
    return {_heroSlotPos.x, _heroSlotPos.y + static_cast<float>(BOARD_ROW_HEIGHT) * e};
  }
  case TurnPhase::MonsterWait:
  case TurnPhase::MonsterLunge:
  case TurnPhase::LootWait:
  case TurnPhase::EndedHold:
    scaleOut = 1.0f;
    return _hasSnapshot ? _heroSlotPos : Vector2{restX, restY};
  }
  scaleOut = 1.0f;
  return {restX, restY};
}

#ifdef CARDGAME_DEBUG_TOOLS
std::string GameScreen::debugPhaseName() const {
  switch (_phase) {
  case TurnPhase::Idle:
    return "Idle";
  case TurnPhase::SnapToSlot:
    return "SnapToSlot";
  case TurnPhase::MonsterWait:
    return "MonsterWait";
  case TurnPhase::MonsterLunge:
    return "MonsterLunge";
  case TurnPhase::LootWait:
    return "LootWait";
  case TurnPhase::ScrollDown:
    return "ScrollDown";
  case TurnPhase::SnapBack:
    return "SnapBack";
  case TurnPhase::EndedHold:
    return "EndedHold";
  }
  return "Idle";
}
#endif // CARDGAME_DEBUG_TOOLS

void GameScreen::handleDragStart(Vector2 mousePos) {
#ifdef CARDGAME_DEBUG_TOOLS
  if (_debugInputCaptured) {
    return; // debug panel owns the pointer this frame
  }
#endif
  if (_game.status != GameStatus::Ready) {
    return;
  }

  float hx = heroBoardX();
  float hy = heroBoardY();
  float slotW = static_cast<float>(BOARD_CARD_WIDTH);
  float slotH = static_cast<float>(BOARD_CARD_HEIGHT);

  Rectangle heroRect = {
    hx - CLICK_PAD, hy - CLICK_PAD, slotW + CLICK_PAD * 2, slotH + CLICK_PAD * 2
  };

  if (CheckCollisionPointRec(mousePos, heroRect)) {
    _dragging = true;
    _dragOffset = {mousePos.x - hx - slotW / 2.0f, mousePos.y - hy - slotH / 2.0f};
    _dragPosition = {mousePos.x - _dragOffset.x, mousePos.y - _dragOffset.y};
    _hoveredCol = -1;
    _hoverValid = false;

    auto& drag = getDragState();
    drag.active = true;
    drag.offset = _dragOffset;
    drag.position = _dragPosition;
    drag.hoveredCol = -1;
    drag.hoverValid = false;

    if (_res) {
      playSfx(*_res, Sfx::DealCard);
    }
  }
}

int GameScreen::computeDropTarget() const {
  float slotW = static_cast<float>(BOARD_CARD_WIDTH);
  float slotH = static_cast<float>(BOARD_CARD_HEIGHT);
  float dragW = slotW * HERO_DRAG_SCALE;
  float dragH = slotH * HERO_DRAG_SCALE;
  Rectangle dragged = {
    _dragPosition.x - dragW / 2.0f, _dragPosition.y - dragH / 2.0f, dragW, dragH
  };

  int row = _game.currentRow;
  if (row < 0 || row >= static_cast<int>(_game.board.size())) {
    return -1;
  }
  int bestCol = -1;
  float bestRatio = DROP_OVERLAP_RATIO;
  for (int col = 0; col < SLOTS_PER_ROW; ++col) {
    if (col >= static_cast<int>(_game.board[row].size())) {
      continue;
    }
    const CardSlot& slot = _game.board[row][col];
    if (isEmptySlot(slot) || slot.consumed) {
      continue;
    }
    if (std::abs(col - _game.currentCol) > 1) {
      continue;
    }
    float cardX = BOARD_X + col * (slotW + BOARD_CARD_GAP);
    Rectangle slotRect = {cardX, static_cast<float>(BOARD_ACTIVE_ROW_Y), slotW, slotH};
    float ratio = rectOverlapRatio(dragged, slotRect);
    if (ratio >= bestRatio) {
      bestRatio = ratio;
      bestCol = col;
    }
  }
  return bestCol;
}

void GameScreen::handleDragMove(Vector2 mousePos) {
  _dragPosition = {mousePos.x - _dragOffset.x, mousePos.y - _dragOffset.y};

  auto& drag = getDragState();
  drag.position = _dragPosition;

  // Web dropzone overlap (T044): >=30% of the dragged hero over a
  // valid slot; the best-overlapping valid column wins.
  _hoveredCol = computeDropTarget();
  _hoverValid = _hoveredCol >= 0;

  drag.hoveredCol = _hoveredCol;
  drag.hoverValid = _hoverValid;
}

void GameScreen::handleDragEnd(Vector2 /*mousePos*/) {
  auto& drag = getDragState();

  int col = computeDropTarget();
  if (col < 0) {
    // Invalid drop: slide back to rest (web back_to_position, 0.5s).
    _phase = TurnPhase::SnapBack;
    _phaseTimer = 0.0f;
    _heroAnimFrom = _dragPosition;
    _dragging = false;
    _hoveredCol = -1;
    _hoverValid = false;
    drag.active = false;
    drag.hoveredCol = -1;
    drag.hoverValid = false;
    return;
  }

  int row = _game.currentRow;
  float slotW = static_cast<float>(BOARD_CARD_WIDTH);
  float slotH = static_cast<float>(BOARD_CARD_HEIGHT);
  float slotX = BOARD_X + col * (slotW + BOARD_CARD_GAP);

  // Capture pre-play presentation state (T044): the snapshot is
  // rendered through the turn so the played/attacking slots can be
  // hidden under their captured-card overlays while logic resolves
  // synchronously underneath.
  int preHp = _game.player.health.current;
  int preShield = _game.player.shield.value;
  _snapshotBoard = _game.board;
  _snapshotItems = _game.player.inventory.items;
  _snapshotRow = row;
  _hasSnapshot = true;
  _playedRow = row;
  _playedCol = col;
  _heroAnimFrom = _dragPosition;
  _heroSlotPos = {slotX + slotW / 2.0f, static_cast<float>(BOARD_ACTIVE_ROW_Y) + slotH / 2.0f};

  const CardSlot& slot = _game.board[row][col];
  _dyingCard = slot.card;
  _dyingActive = true;
  _dieTimer = 0.0f;
  _snapshotBoard[row][col].placed = false;

  bool monsterBelow = false;
  if (
    row + 1 < static_cast<int>(_game.board.size()) &&
    col < static_cast<int>(_game.board[row + 1].size())
  ) {
    const CardSlot& nextSlot = _game.board[row + 1][col];
    monsterBelow =
      !isEmptySlot(nextSlot) && !nextSlot.consumed && nextSlot.card.cardType == CardType::Monster;
    if (monsterBelow) {
      _attackingCard = nextSlot.card;
      _snapshotBoard[row + 1][col].placed = false;
    }
  }
  _hasAttacking = monsterBelow;
  _bubbleTimer = 0.0f;
  _hasLoot = false;
  _lootArmed = false;

#ifdef CARDGAME_DEBUG_TOOLS
  logic::PlayerSummary beforeSummary = logic::summarizePlayer(_game);
#endif
  bool wasInChest = _game.inChest;
  CardEffect effect = _hasActiveConfig ? logic::playCard(_game, row, col, _rng, _activeConfig)
                                       : logic::playCard(_game, row, col, _rng);
  if (wasInChest && !_game.inChest) {
    _activeConfig = _regs.levels.size() > 0 ? _regs.levels.toLevelConfig(_game.currentLevel)
                                            : logic::getLevelConfig(_game.currentLevel);
    _hasActiveConfig = true;
  }
  data::enrichBoard(_game.board, _regs.cards, _regs.items, _game.currentBiome);
#ifdef CARDGAME_DEBUG_TOOLS
  _lastTrace = logic::makeTurnTrace(beforeSummary, row, col, _dyingCard, effect, _game);
  _hasLastTrace = true;
  if (_traceWriter.isOpen()) {
    _traceWriter.writeCardPlayed(_lastTrace);
    std::string replacement;
    int replacementRow = -1;
    int replacementCol = -1;
    if (
      effect.monsterAttacked && row + 1 < static_cast<int>(_game.board.size()) &&
      col < static_cast<int>(_game.board[row + 1].size())
    ) {
      replacementRow = row + 1;
      replacementCol = col;
      const Card& loot = _game.board[replacementRow][replacementCol].card;
      replacement = logic::cardTypeToScenarioString(loot.cardType) + ":" + loot.slug;
    }
    _traceWriter.writeCardResolved(_lastTrace, replacement, replacementRow, replacementCol);
  }
#endif
  if (effect.soundEffect != Sfx::None) {
    playSfx(*_res, effect.soundEffect);
  }

  _turnMonsterAttacked = effect.monsterAttacked;
  _chestExitTurn = wasInChest && !_game.inChest;
  _endSwitched = false;

  if (
    effect.monsterAttacked && row + 1 < static_cast<int>(_game.board.size()) &&
    col < static_cast<int>(_game.board[row + 1].size())
  ) {
    _lootCard = _game.board[row + 1][col].card;
    _lootRow = row + 1;
    _lootCol = col;
    _hasLoot = true;
  }

  // Display deferral (T044 best-UX ruling): the played card's own
  // HP/shield delta shows now; a passive monster's hit stays hidden
  // until the lunge lands (updatePhase), matching the web watchers.
  int playedHpDelta = effect.healed - effect.hpDamage;
  int playedShieldDelta = effect.shieldGained - effect.shieldAbsorbed;
  int liveMaxHp = logic::calcMaxHp(_game.player.inventory.items, _game.player.health.max);
  int deferredHp = preHp + playedHpDelta;
  if (deferredHp < 0) {
    deferredHp = 0;
  }
  if (deferredHp > liveMaxHp) {
    deferredHp = liveMaxHp;
  }
  int deferredShield = preShield + playedShieldDelta;
  if (deferredShield < 0) {
    deferredShield = 0;
  }
  triggerFeedback(preHp, preShield, deferredHp, deferredShield);
  if (effect.monsterAttacked) {
    _deferDisplay = true;
    _displayHp = deferredHp;
    _displayShield = deferredShield;
  } else {
    _deferDisplay = false;
    _displayHp = _game.player.health.current;
    _displayShield = _game.player.shield.value;
  }

  // Gold coins fly from the played slot to the HUD counter (T044).
  if (effect.goldEarned > 0) {
    int coinCount = effect.goldEarned < 8 ? effect.goldEarned : 8;
    Vector2 hudGoldPos = {DESIGN_WIDTH - 110.0f, 26.0f};
    for (int i = 0; i < coinCount; ++i) {
      _coins.push_back(CoinAnim{_heroSlotPos, hudGoldPos, 0.0f, static_cast<float>(i) * 0.04f});
    }
  }

  _phase = TurnPhase::SnapToSlot;
  _phaseTimer = 0.0f;
  _dragging = false;
  _hoveredCol = -1;
  _hoverValid = false;

  drag.active = false;
  drag.hoveredCol = -1;
  drag.hoverValid = false;
}

int GameScreen::calculateScore() const {
#if defined(CARDGAME_TEST_HOOKS) && !defined(PLATFORM_ANDROID)
  if (const char* status = std::getenv("GAME_TEST_STATUS")) {
    const std::string testStatus = status;
    if (testStatus == "win" || testStatus == "lose") {
      return _game.goldEarned; // neutral test fixture
    }
  }
#endif
  return _game.goldEarned + _game.currentLevel * 10;
}

void GameScreen::draw() {
  if (!_res) {
    return;
  }

  ClearBackground(BLACK);

  bool revealHidden = false;
#ifdef CARDGAME_DEBUG_TOOLS
  revealHidden = _debugRevealHidden;
#endif

  // Turn presentation (T044): during a turn's phases the pre-play
  // snapshot renders (played/attacking slots hidden under captured
  // overlays); at scroll end the snapshot coincides with live state.
  bool useSnapshot = _hasSnapshot && _phase != TurnPhase::Idle;
  const std::vector<std::vector<CardSlot>>& boardRef = useSnapshot ? _snapshotBoard : _game.board;
  int displayRow = useSnapshot ? _snapshotRow : _game.currentRow;
  const std::vector<Card>& itemsRef = useSnapshot ? _snapshotItems : _game.player.inventory.items;
  float offsetY = rowScrollOffset();

  render::drawBoard(
    *_res,
    boardRef,
    displayRow,
    BOARD_X,
    BOARD_ACTIVE_ROW_Y,
    itemsRef,
    (_phase == TurnPhase::Idle && _dragging) ? _hoveredCol : -1,
    (_phase == TurnPhase::Idle && _dragging) ? _hoverValid : false,
    revealHidden,
    offsetY,
    useSnapshot ? -1.0f : dealTimeForDraw(),
    _phase == TurnPhase::ScrollDown ? std::min(_phaseTimer / SCROLL_DURATION, 1.0f) : -1.0f
  );
#ifdef CARDGAME_DEBUG_TOOLS
  if (_debugRevealHidden) {
    render::drawDebugBoard(_game, debugAnimationInfo(), BOARD_X, BOARD_ACTIVE_ROW_Y);
  }
#endif

  float slotW = static_cast<float>(BOARD_CARD_WIDTH);
  float slotH = static_cast<float>(BOARD_CARD_HEIGHT);

  // Played card death fade (web `die`: hold to 50%, then fade).
  if (_dyingActive && _playedCol >= 0) {
    float deathT = std::min(_dieTimer / DIE_DURATION, 1.0f);
    float alpha = 1.0f;
    if (deathT > 0.5f) {
      alpha = 1.0f - anim::easeOutQuart((deathT - 0.5f) * 2.0f);
    }
    float deathX = BOARD_X + _playedCol * (slotW + BOARD_CARD_GAP);
    float deathY = static_cast<float>(BOARD_ACTIVE_ROW_Y) + offsetY;
    render::drawCard(*_res, _dyingCard, deathX, deathY, slotW, slotH, true, itemsRef, alpha);
  }

  // Map rail (T042): web shows it only with the map item in the main
  // location. Drawn before the hero: a dragged hero (1.25x) paints over
  // the rail instead of under it; residual overlap at the last column is
  // accepted cosmetic.
  if (!_game.inChest && logic::hasItem(_game.player.inventory.items, Cards::Map)) {
    render::drawMap(
      *_res, _game.board, _game.currentRow, MAP_X, MENU_BAR_H, MAP_WIDTH, DESIGN_HEIGHT - MENU_BAR_H
    );
  }

  float heroScale = 1.0f;
  Vector2 heroPos = heroDisplayCenter(heroScale);
  bool isReady =
    (_game.status == GameStatus::Ready && _phase == TurnPhase::Idle && !_dragging &&
     !inputLocked());
  bool isDraggingVis =
    _dragging || _phase == TurnPhase::SnapToSlot || _phase == TurnPhase::SnapBack;

  // Hero feedback (T044): hit bounce scales the whole card; gain
  // scales only the HP/shield readout.
  auto bounceFactor = [](float timer) {
    if (timer >= HIT_BOUNCE_DURATION) {
      return 1.0f;
    }
    if (timer < HIT_BOUNCE_DURATION / 2.0f) {
      return anim::lerp(1.0f, 0.75f, timer / (HIT_BOUNCE_DURATION / 2.0f));
    }
    return anim::lerp(
      0.75f, 1.0f, (timer - HIT_BOUNCE_DURATION / 2.0f) / (HIT_BOUNCE_DURATION / 2.0f)
    );
  };
  float bounce = std::min(bounceFactor(_loseLifeTimer), bounceFactor(_loseShieldTimer));
  heroScale *= bounce;

  auto gainScale = [](float timer) {
    if (timer < 0.35f) {
      return 1.0f + 0.25f * anim::easeOutQuart(timer / 0.35f);
    }
    if (timer < GAIN_FEEDBACK_WINDOW) {
      return 1.25f - 0.25f * anim::easeOutQuart((timer - 0.35f) / 0.35f);
    }
    return 1.0f;
  };

  std::string_view hitKey;
  int hitFrame = -1;
  if (_loseLifeTimer < HIT_STRIP_DURATION) {
    hitKey = TexKeys::Hit;
    hitFrame = std::min(9, static_cast<int>(_loseLifeTimer / HIT_STRIP_DURATION * 10.0f));
  } else if (_loseShieldTimer < HIT_STRIP_DURATION) {
    hitKey = TexKeys::Shards;
    hitFrame = std::min(9, static_cast<int>(_loseShieldTimer / HIT_STRIP_DURATION * 10.0f));
  }

  render::drawHeroOnBoard(
    *_res,
    _hero,
    heroPos.x,
    heroPos.y,
    heroScale,
    isReady,
    isDraggingVis,
    _displayHp,
    _game.player.health.max,
    _displayShield,
    hitKey,
    hitFrame,
    gainScale(_gainLifeTimer),
    gainScale(_gainShieldTimer),
    _loseLifeTimer < LOSE_FEEDBACK_WINDOW
  );

  // Attacking monster (T044): static under the bubble during the
  // wait, then the web monster_attack piecewise lunge (ty to 85%,
  // scale to 1.2 by 50%, hold to 85%, settle+fade by 100%). Drawn
  // after the hero so it lands on top of it.
  if (
    _hasAttacking && _playedCol >= 0 &&
    (_phase == TurnPhase::SnapToSlot || _phase == TurnPhase::MonsterWait ||
     _phase == TurnPhase::MonsterLunge)
  ) {
    float monsterX = BOARD_X + _playedCol * (slotW + BOARD_CARD_GAP);
    float monsterY = static_cast<float>(BOARD_ACTIVE_ROW_Y - BOARD_ROW_HEIGHT) + offsetY;
    float translateY = 0.0f;
    float scale = 1.0f;
    float alpha = 1.0f;
    if (_phase == TurnPhase::MonsterLunge) {
      float t = std::min(_phaseTimer / MONSTER_LUNGE_DURATION, 1.0f);
      if (t < 0.5f) {
        float k = anim::easeOutQuart(t / 0.5f);
        translateY = slotH * 0.85f * k;
        scale = anim::lerp(0.85f, 1.2f, k);
      } else if (t < 0.85f) {
        translateY = slotH * 0.85f;
        scale = 1.2f;
      } else {
        float k = anim::easeOutQuart((t - 0.85f) / 0.15f);
        translateY = slotH * anim::lerp(0.85f, 1.0f, k);
        scale = anim::lerp(1.2f, 1.0f, k);
        alpha = 1.0f - k;
      }
    }
    float drawW = slotW * scale;
    float drawH = slotH * scale;
    float centerX = monsterX + slotW / 2.0f;
    float centerY = monsterY + slotH / 2.0f + translateY;
    render::drawCard(
      *_res,
      _attackingCard,
      centerX - drawW / 2.0f,
      centerY - drawH / 2.0f,
      drawW,
      drawH,
      true,
      itemsRef,
      alpha
    );
    if (_bubbleTimer < BUBBLE_DURATION) {
      render::drawMonsterBubble(
        *_res, monsterX, monsterY, slotW, slotH, _bubbleTimer / BUBBLE_DURATION
      );
    }
  }

  // Loot pop-in (web .card.loot: 0.5s invisible delay, 0.25s scale-up).
  if (_hasLoot && _lootArmed && _playedCol >= 0) {
    float popT = (_lootTimer - LOOT_DELAY) / LOOT_POP_DURATION;
    if (popT > 0.0f && popT <= 1.0f) {
      float popScale = anim::easeOutQuart(std::min(popT, 1.0f));
      float cardX = BOARD_X + _lootCol * (slotW + BOARD_CARD_GAP);
      float cardY =
        static_cast<float>(BOARD_ACTIVE_ROW_Y) -
        static_cast<float>(_lootRow - displayRow) * static_cast<float>(BOARD_ROW_HEIGHT) + offsetY;
      float drawW = slotW * popScale;
      float drawH = slotH * popScale;
      render::drawCard(
        *_res,
        _lootCard,
        cardX + (slotW - drawW) / 2.0f,
        cardY + (slotH - drawH) / 2.0f,
        drawW,
        drawH,
        true,
        _game.player.inventory.items,
        1.0f
      );
    }
  }

  // Gold coins flying to the HUD counter.
  if (!_coins.empty() && _res->hasTex(std::string(TexKeys::Icons))) {
    const Texture2D& iconsTex = _res->tex(std::string(TexKeys::Icons));
    for (const auto& coin : _coins) {
      if (coin.timer < coin.delay) {
        continue;
      }
      float t = std::min((coin.timer - coin.delay) / COIN_FLY_DURATION, 1.0f);
      float e = anim::easeOutQuart(t);
      float cx = anim::lerp(coin.from.x, coin.to.x, e);
      float cy = anim::lerp(coin.from.y, coin.to.y, e);
      float size = 18.0f;
      DrawTexturePro(
        iconsTex,
        SpriteRects::Icons::Star,
        {cx - size / 2.0f, cy - size / 2.0f, size, size},
        {0, 0},
        0.0f,
        Fade(WHITE, 1.0f - t * 0.3f)
      );
    }
  }

  // Bottom-strip inventory icons (T040; replaces the old left hero panel).
  // The strip sits below the hero's resting rect at every column.
  render::drawInventoryIcons(
    *_res, _game.player.inventory.items, INVENTORY_STRIP_X, INVENTORY_STRIP_Y
  );

  std::string biomeName = _game.currentBiome;
  if (!biomeName.empty()) {
    const data::BiomeData biome = _regs.biomes.getBiome(biomeName);
    if (!biome.name.empty()) {
      biomeName = biome.name;
    }
  }
  render::drawHud(*_res, _game.currentLevel, biomeName, _game.goldEarned, _game.effects);

  // Level/location banner (T044): web .level band slides in/out over
  // the board centre while the deal cascade runs.
  if (_bannerActive && _bannerTimer < BANNER_TOTAL_DURATION) {
    const float bannerH = 128.0f * (static_cast<float>(BOARD_CARD_HEIGHT) / 168.0f);
    float enterT = std::min(_bannerTimer / 0.5f, 1.0f);
    float leaveT = 0.0f;
    if (_bannerTimer > BANNER_LOCK_DURATION) {
      leaveT = std::min((_bannerTimer - BANNER_LOCK_DURATION) / 0.5f, 1.0f);
    }
    float slideY = -(1.0f - anim::easeOutQuart(enterT)) * 2.0f * bannerH +
                   anim::easeOutQuart(leaveT) * 2.0f * bannerH;
    float bannerY = DESIGN_HEIGHT / 2.0f - bannerH / 2.0f + slideY;
    const Color bannerBg = {22, 21, 18, 255}; // web #161512
    DrawRectangleRec({0, bannerY, static_cast<float>(DESIGN_WIDTH), bannerH}, bannerBg);
    Vector2 textSize = render::measureText(*_res, render::TextStyle::Heading, _bannerText.c_str());
    render::drawText(
      *_res,
      render::TextStyle::Heading,
      _bannerText.c_str(),
      (DESIGN_WIDTH - textSize.x) / 2.0f,
      bannerY + (bannerH - textSize.y) / 2.0f,
      Colors::BodyGold
    );
  }
}

#ifdef CARDGAME_DEBUG_TOOLS
// --- T039 explicit inspection/mutation APIs ---------------------------------
// All mutations validate bounds, preserve CardSlot invariants (placed /
// consumed), and re-enrich so rendering never sees stale art. None of them
// draw from _rng, so enabling the lab cannot perturb a run.

int GameScreen::debugScore() const {
  return calculateScore();
}

DebugAnimationInfo GameScreen::debugAnimationInfo() const {
  DebugAnimationInfo info;
  info.dragging = _dragging;
  info.snapping = _phase == TurnPhase::SnapToSlot || _phase == TurnPhase::SnapBack;
  info.cardDying = _dyingActive;
  info.monsterAttacking = _phase == TurnPhase::MonsterLunge;
  info.delaying = _phase != TurnPhase::Idle || inputLocked();
  info.hoveredCol = _hoveredCol;
  info.hoverValid = _hoverValid;
  info.dyingRow = _playedRow;
  info.dyingCol = _playedCol;
  info.attackingRow = _hasAttacking ? _playedRow + 1 : -1;
  info.attackingCol = _playedCol;
  info.delayTimer = _phaseTimer;
  info.snapTimer = _phase == TurnPhase::SnapToSlot ? _phaseTimer : 0.0f;
  info.deathTimer = _dieTimer;
  info.attackTimer = _phase == TurnPhase::MonsterLunge ? _phaseTimer : 0.0f;
  info.effectCount = _game.effects.size();
  info.dragPosition = _dragPosition;
  info.phase = debugPhaseName();
  info.phaseTimer = _phaseTimer;
  info.dealing = _dealActive;
  info.bannerVisible = _bannerActive && _bannerTimer < BANNER_TOTAL_DURATION;
  return info;
}

StateSnapshot GameScreen::debugSnapshot() const {
  StateSnapshot snapshot = logic::captureSnapshot(_game, _rng);
  snapshot.activeConfig = _activeConfig;
  snapshot.hasActiveConfig = _hasActiveConfig;
  return snapshot;
}

void GameScreen::debugResetTransientState() {
  _dragging = false;
  _phase = TurnPhase::Idle;
  _phaseTimer = 0.0f;
  _hasSnapshot = false;
  _snapshotBoard.clear();
  _snapshotItems.clear();
  _dyingActive = false;
  _dieTimer = 0.0f;
  _hasAttacking = false;
  _bubbleTimer = 0.0f;
  _hasLoot = false;
  _lootArmed = false;
  _lootTimer = 0.0f;
  _deferDisplay = false;
  _displayHp = _game.player.health.current;
  _displayShield = _game.player.shield.value;
  _loseLifeTimer = _loseShieldTimer = _gainLifeTimer = _gainShieldTimer = 10.0f;
  _dealActive = false;
  _dealTimer = 0.0f;
  _bannerActive = false;
  _bannerTimer = 0.0f;
  _coins.clear();
  _turnMonsterAttacked = false;
  _chestExitTurn = false;
  _endSwitched = false;
  _hoveredCol = -1;
  _hoverValid = false;
  _playedRow = -1;
  _playedCol = -1;
  _lootRow = -1;
  _lootCol = -1;
  _dragPosition = {0, 0};
  _heroAnimFrom = {0, 0};
  _heroSlotPos = {0, 0};
  _hasLastTrace = false;
  DragState& drag = getDragState();
  drag.active = false;
  drag.hoveredCol = -1;
  drag.hoverValid = false;
  drag.position = {0, 0};
}

bool GameScreen::debugRestore(const StateSnapshot& snapshot) {
  logic::restoreSnapshot(snapshot, _game, _rng);
  if (snapshot.hasActiveConfig) {
    _activeConfig = snapshot.activeConfig;
    _hasActiveConfig = true;
  }
  debugResetTransientState();
  return true;
}

namespace {

bool slotInBounds(const GameState& state, int row, int col) {
  return row >= 0 && row < static_cast<int>(state.board.size()) && col >= 0 &&
         col < static_cast<int>(state.board[static_cast<size_t>(row)].size());
}

} // anonymous namespace

bool GameScreen::debugInjectCard(int row, int col, const Card& card) {
  if (!slotInBounds(_game, row, col)) {
    return false;
  }
  CardSlot& slot = _game.board[static_cast<size_t>(row)][static_cast<size_t>(col)];
  slot.card = card;
  slot.placed = true;
  slot.consumed = false;
  data::enrichBoard(_game.board, _regs.cards, _regs.items, _game.currentBiome);
  return true;
}

bool GameScreen::debugClearCard(int row, int col) {
  if (!slotInBounds(_game, row, col)) {
    return false;
  }
  CardSlot& slot = _game.board[static_cast<size_t>(row)][static_cast<size_t>(col)];
  slot.card = Card{"", CardType::Monster, 0, "", "", 0, 0, 0, 0, ""};
  slot.placed = false;
  slot.consumed = false;
  slot.revealed = false;
  return true;
}

bool GameScreen::debugConsumeCard(int row, int col) {
  if (!slotInBounds(_game, row, col)) {
    return false;
  }
  CardSlot& slot = _game.board[static_cast<size_t>(row)][static_cast<size_t>(col)];
  if (!slot.placed) {
    return false;
  }
  slot.consumed = true;
  return true;
}

bool GameScreen::debugAddItem(const std::string& slug) {
  // T039 allowMultiple ruling: enforced here (debug/scenario/sim layer).
  // Production pickup in logic::playCard has no registry access and is
  // unchanged; check-data validates starting-item duplicates against this.
  // Unknown slugs are rejected (no silent fallback cards via the lab API).
  const data::ItemEntry* entry = _regs.items.entry(slug);
  if (!entry) {
    return false;
  }
  if (!entry->allowMultiple && logic::hasItem(_game.player.inventory.items, slug)) {
    return false;
  }
  _game.player.inventory.items.push_back(_regs.items.getItem(slug));
  return true;
}

bool GameScreen::debugRemoveItem(const std::string& slug) {
  return logic::removeFirstItem(_game.player.inventory.items, slug);
}

bool GameScreen::debugSetPlayer(int health, int shield, int gold) {
  int maxHp = logic::calcMaxHp(_game.player.inventory.items, _game.player.health.max);
  _game.player.health.current = std::min(std::max(health, 0), std::max(maxHp, 0));
  _game.player.shield.value = std::max(shield, 0);
  _game.player.gold.amount = std::max(gold, 0);
  return true;
}

void GameScreen::debugRegenerate(uint32_t seed) {
  _rng.seed(seed);
  _runSeed = seed;
  _hasRunSeed = true;
  debugResetTransientState();
  generateBoard();
  if (_traceWriter.isOpen()) {
    _traceWriter.writeRegenerated(seed, logic::boardFingerprint(_game));
  }
}

bool GameScreen::debugApplyScenario(
  const logic::Scenario& scenario, logic::ScenarioDiagnostics& diagnostics
) {
  // Atomic from the caller's perspective: any failure restores the exact
  // pre-apply snapshot (state + RNG + active config) and transient state.
  StateSnapshot before = debugSnapshot();
  auto fail = [this, &before]() {
    debugRestore(before);
    return false;
  };

  if (scenario.hasSeed) {
    _rng.seed(scenario.seed);
    _runSeed = scenario.seed;
    _hasRunSeed = true;
  }
  _game.currentLevel = scenario.level;
  _game.inChest = scenario.inChest;
  _game.chestType = scenario.chestType;
  _game.chestRowsRemaining = 0;
  _game.visitedBiomes.clear();

  if (!scenario.heroSlug.empty()) {
    // Registry is lookup/defaults data (account save remains the playable
    // source of truth in production): scenario heroes adopt registry base
    // stats. Unknown slugs fall back to HeroRegistry defaults.
    data::HeroData heroData = _regs.heroes.getHero(scenario.heroSlug);
    _game.player.heroSlug = heroData.slug;
    _game.player.health.max = heroData.lifeMax;
  }

  if (scenario.levelConfigOverrides.has_value()) {
    generateBoardWithConfig(scenario.levelConfigOverrides.value());
  } else {
    generateBoard();
  }
  if (scenario.boardMode == "scripted") {
    // Scripted boards start empty: operations define every placed slot.
    for (auto& rowSlots : _game.board) {
      for (auto& slot : rowSlots) {
        slot.card = Card{"", CardType::Monster, 0, "", "", 0, 0, 0, 0, ""};
        slot.placed = false;
        slot.consumed = false;
        slot.revealed = false;
      }
    }
  }
  if (!scenario.biome.empty()) {
    _game.currentBiome = scenario.biome;
  }

  // Starting items replace the inventory when the field is present (an
  // explicit empty list means empty inventory); allowMultiple is enforced
  // and unknown slugs rejected.
  if (scenario.hasStartingItems) {
    _game.player.inventory.items.clear();
    for (const auto& slug : scenario.startingItems) {
      const data::ItemEntry* entry = _regs.items.entry(slug);
      if (!entry) {
        diagnostics.addError("starting item '" + slug + "' is unknown");
        return fail();
      }
      if (!entry->allowMultiple && logic::hasItem(_game.player.inventory.items, slug)) {
        diagnostics.addError("starting item '" + slug + "' violates allowMultiple=false");
        return fail();
      }
      _game.player.inventory.items.push_back(_regs.items.getItem(slug));
    }
  }
  if (scenario.playerHealth >= 0) {
    _game.player.health.current = scenario.playerHealth;
  }
  if (scenario.playerShield >= 0) {
    _game.player.shield.value = scenario.playerShield;
  }
  if (scenario.playerGold >= 0) {
    _game.player.gold.amount = scenario.playerGold;
  }
  int maxHp = logic::calcMaxHp(_game.player.inventory.items, _game.player.health.max);
  _game.player.health.current = std::min(std::max(_game.player.health.current, 0), maxHp);
  _game.player.shield.value = std::max(_game.player.shield.value, 0);
  _game.player.gold.amount = std::max(_game.player.gold.amount, 0);

  // Item operations go through the registry-aware helpers so injected
  // items carry art and allowMultiple is enforced; board ops use pure logic.
  logic::Scenario boardOnly = scenario;
  std::vector<logic::ScenarioOp> boardOps;
  for (const auto& op : scenario.operations) {
    if (op.op == "addItem") {
      if (!debugAddItem(op.itemSlug)) {
        diagnostics.addError(
          "addItem '" + op.itemSlug + "' rejected (unknown slug or allowMultiple policy)"
        );
        return fail();
      }
    } else if (op.op == "removeItem") {
      if (!debugRemoveItem(op.itemSlug)) {
        diagnostics.addWarning("removeItem '" + op.itemSlug + "' not in inventory");
      }
    } else {
      boardOps.push_back(op);
    }
  }
  boardOnly.operations = boardOps;
  if (!logic::applyScenarioOperations(boardOnly, _game, diagnostics)) {
    return fail();
  }
  data::enrichBoard(_game.board, _regs.cards, _regs.items, _game.currentBiome);
  debugResetTransientState();
  _game.currentRow = 0;
  _game.currentCol = 1;
  _game.status = GameStatus::Ready;
  return true;
}

bool GameScreen::debugReloadData() {
  data::AllRegistries fresh;
  data::DataDiagnostics diagnostics;
  bool ok = data::loadAllRegistriesStrict(fresh, diagnostics);
  _reloadDiagnostics = diagnostics;
  if (!ok) {
    // Keep last-good registries; board and account save untouched.
    for (const auto& error : diagnostics.errors) {
      TraceLog(LOG_WARNING, "DATA RELOAD FAILED: %s", error.c_str());
    }
#ifdef CARDGAME_DEBUG_TOOLS
    if (_traceWriter.isOpen()) {
      _traceWriter.writeDataReload(false, diagnostics.errors);
    }
#endif
    return false;
  }
  _regs = std::move(fresh);
  // Policy ruling: re-enrich only, never regenerate the current board.
  data::enrichBoard(_game.board, _regs.cards, _regs.items, _game.currentBiome);
#ifdef CARDGAME_DEBUG_TOOLS
  if (_traceWriter.isOpen()) {
    _traceWriter.writeDataReload(true, diagnostics.warnings);
  }
#endif
  return true;
}

logic::Scenario GameScreen::debugExportScenario() const {
  logic::Scenario scenario;
  scenario.name = "exported-board";
  scenario.heroSlug = _game.player.heroSlug;
  scenario.hasSeed = _hasRunSeed;
  scenario.seed = _runSeed;
  scenario.hasStartingItems = true;
  scenario.level = _game.currentLevel;
  scenario.boardMode = "scripted";
  scenario.inChest = _game.inChest;
  scenario.chestType = _game.chestType;
  scenario.biome = _game.currentBiome;
  scenario.playerHealth = _game.player.health.current;
  scenario.playerShield = _game.player.shield.value;
  scenario.playerGold = _game.player.gold.amount;
  scenario.levelConfigOverrides = _activeConfig;
  for (const auto& item : _game.player.inventory.items) {
    scenario.startingItems.push_back(item.slug);
  }
  for (int row = 0; row < static_cast<int>(_game.board.size()); ++row) {
    for (int col = 0; col < static_cast<int>(_game.board[row].size()); ++col) {
      const CardSlot& slot = _game.board[row][col];
      if (isEmptySlot(slot)) {
        continue;
      }
      logic::ScenarioOp op;
      op.op = "set";
      op.row = row;
      op.col = col;
      op.card = slot.card;
      scenario.operations.push_back(op);
      if (slot.consumed) {
        logic::ScenarioOp consume;
        consume.op = "consume";
        consume.row = row;
        consume.col = col;
        scenario.operations.push_back(consume);
      }
    }
  }
  return scenario;
}
#endif // CARDGAME_DEBUG_TOOLS

} // namespace game
