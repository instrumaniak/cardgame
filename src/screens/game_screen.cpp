// src/screens/game_screen.cpp — Game screen implementation
#include "screens/game_screen.h"

#include "anim/easing.h"
#include "core/constants.h"
#include "core/persistence.h"
#include "core/sfx.h"
#include "core/slugs.h"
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

  _delayTimer = 0.0f;
  _isDelaying = false;
  _dragging = false;
  _snapping = false;
  _cardDying = false;
  _monsterAttacking = false;

  initGameState();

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

  if (_isDelaying) {
    updateDelay(dt);
    if (_cardDying) {
      updateDeath(dt);
    }
    if (_monsterAttacking) {
      updateAttack(dt);
    }
    if (_snapping) {
      updateSnap(dt);
    }
    return;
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
    break;
  }
  }
}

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

void GameScreen::handleDragMove(Vector2 mousePos) {
  _dragPosition = {mousePos.x - _dragOffset.x, mousePos.y - _dragOffset.y};

  auto& drag = getDragState();
  drag.position = _dragPosition;

  float heroCenterX = _dragPosition.x;
  float heroCenterY = _dragPosition.y;

  _hoveredCol = -1;
  _hoverValid = false;

  float slotW = static_cast<float>(BOARD_CARD_WIDTH);
  float slotH = static_cast<float>(BOARD_CARD_HEIGHT);

  for (int col = 0; col < SLOTS_PER_ROW; ++col) {
    float cardX = BOARD_X + col * (slotW + BOARD_CARD_GAP);
    float cardY = BOARD_ACTIVE_ROW_Y;

    if (
      heroCenterX >= cardX && heroCenterX <= cardX + slotW && heroCenterY >= cardY &&
      heroCenterY <= cardY + slotH
    ) {
      _hoveredCol = col;

      int row = _game.currentRow;
      if (col < static_cast<int>(_game.board[row].size())) {
        const CardSlot& slot = _game.board[row][col];
        int colDist = std::abs(col - _game.currentCol);
        _hoverValid = !isEmptySlot(slot) && !slot.consumed && colDist <= 1;
      }
      break;
    }
  }

  drag.hoveredCol = _hoveredCol;
  drag.hoverValid = _hoverValid;
}

void GameScreen::handleDragEnd(Vector2 /*mousePos*/) {
  auto& drag = getDragState();

  if (_hoverValid && _hoveredCol >= 0) {
    int row = _game.currentRow;
    int col = _hoveredCol;

    // Capture state before playCard() advances the turn
    const CardSlot& slot = _game.board[row][col];
    _dyingCard = slot.card;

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
      }
    }

    // Trace capture (no RNG draws: summaries only) around production play.
    // Lab builds only: shipping binaries contain no trace capture code.
#ifdef CARDGAME_DEBUG_TOOLS
    logic::PlayerSummary beforeSummary = logic::summarizePlayer(_game);
#endif
    bool wasInChest = _game.inChest;
    CardEffect effect = _hasActiveConfig ? logic::playCard(_game, row, col, _rng, _activeConfig)
                                         : logic::playCard(_game, row, col, _rng);
    // Chest exit restores the main board without regenerating it (T043):
    // refresh the active loot config back to the main level config.
    if (wasInChest && !_game.inChest) {
      _activeConfig = _regs.levels.size() > 0 ? _regs.levels.toLevelConfig(_game.currentLevel)
                                              : logic::getLevelConfig(_game.currentLevel);
      _hasActiveConfig = true;
    }
    // A slain monster is replaced by loot, which may itself be a monster with
    // no sprite data. Re-enrich so every visible card has art.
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

    // Start snap animation toward the hero's resting position
    _snapping = true;
    _snapStart = _dragPosition;
    _snapEnd = {
      heroBoardX() + static_cast<float>(BOARD_CARD_WIDTH) / 2.0f,
      heroBoardY() + static_cast<float>(BOARD_CARD_HEIGHT) / 2.0f
    };
    _snapTimer = 0.0f;

    // Start death animation for the played card
    _cardDying = true;
    _dyingRow = row;
    _dyingCol = col;
    _deathTimer = 0.0f;

    // Start monster attack animation only when checkMonsterPlay() attacked.
    if (effect.monsterAttacked) {
      _monsterAttacking = true;
      _attackingRow = row;
      _attackingCol = col;
      _attackTimer = 0.0f;
      _isDelaying = true;
      _delayTimer = DEATH_DURATION + ATTACK_DURATION;
    } else {
      _isDelaying = true;
      _delayTimer = DEATH_DURATION;
    }
  }

  _dragging = false;
  _hoveredCol = -1;
  _hoverValid = false;

  drag.active = false;
  drag.hoveredCol = -1;
  drag.hoverValid = false;
}

void GameScreen::updateDelay(float dt) {
  _delayTimer -= dt;
  if (_delayTimer <= 0.0f) {
    _isDelaying = false;
    _cardDying = false;
    _monsterAttacking = false;
  }
}

void GameScreen::updateSnap(float dt) {
  _snapTimer += dt;
  float t = std::min(_snapTimer / SNAP_DURATION, 1.0f);
  t = anim::easeOut(t);

  _dragPosition.x = anim::lerp(_snapStart.x, _snapEnd.x, t);
  _dragPosition.y = anim::lerp(_snapStart.y, _snapEnd.y, t);

  auto& drag = getDragState();
  drag.position = _dragPosition;

  if (t >= 1.0f) {
    _snapping = false;
    _dragPosition = _snapEnd;
    drag.position = _snapEnd;
  }
}

void GameScreen::updateDeath(float dt) {
  _deathTimer += dt;
}

void GameScreen::updateAttack(float dt) {
  _attackTimer += dt;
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
  render::drawBoard(
    *_res,
    _game.board,
    _game.currentRow,
    BOARD_X,
    BOARD_ACTIVE_ROW_Y,
    _game.player.inventory.items,
    _hoveredCol,
    _hoverValid,
    revealHidden
  );
#ifdef CARDGAME_DEBUG_TOOLS
  if (_debugRevealHidden) {
    render::drawDebugBoard(_game, debugAnimationInfo(), BOARD_X, BOARD_ACTIVE_ROW_Y);
  }
#endif

  float hx = heroBoardX() + static_cast<float>(BOARD_CARD_WIDTH) / 2.0f;
  float hy = heroBoardY() + static_cast<float>(BOARD_CARD_HEIGHT) / 2.0f;
  bool isReady = (_game.status == GameStatus::Ready && !_dragging && !_snapping);
  bool isDragging = _dragging || _snapping;

  if (isDragging) {
    hx = _dragPosition.x;
    hy = _dragPosition.y;
  }

  float heroScale = 1.0f;
  if (isDragging) {
    heroScale = HERO_DRAG_SCALE;
  }

  // Played card fades out where it was dropped (active row).
  if (_cardDying && _dyingRow >= 0 && _dyingCol >= 0) {
    float deathT = std::min(_deathTimer / DEATH_DURATION, 1.0f);
    float deathX = BOARD_X + _dyingCol * (BOARD_CARD_WIDTH + BOARD_CARD_GAP);
    float deathY = BOARD_ACTIVE_ROW_Y;
    render::drawCard(
      *_res,
      _dyingCard,
      deathX,
      deathY,
      static_cast<float>(BOARD_CARD_WIDTH),
      static_cast<float>(BOARD_CARD_HEIGHT),
      true,
      _game.player.inventory.items,
      1.0f - deathT
    );
  }

  if (_monsterAttacking && _attackingRow >= 0 && _attackingCol >= 0) {
    float attackT = std::min(_attackTimer / ATTACK_DURATION, 1.0f);
    float delayRatio = ATTACK_DELAY / ATTACK_DURATION;

    if (attackT > delayRatio) {
      float animT = (attackT - delayRatio) / (1.0f - delayRatio);
      animT = std::min(animT, 1.0f);

      float slotW = static_cast<float>(BOARD_CARD_WIDTH);
      float slotH = static_cast<float>(BOARD_CARD_HEIGHT);
      float monsterX = BOARD_X + _attackingCol * (slotW + BOARD_CARD_GAP);
      float monsterY = BOARD_ACTIVE_ROW_Y - BOARD_ROW_HEIGHT;

      float translateY = slotH * 0.85f * anim::easeOut(animT);
      float scale = 1.0f + 0.2f * anim::easeOut(animT);
      float alpha = 1.0f;
      if (animT > 0.5f) {
        alpha = 1.0f - (animT - 0.5f) / 0.5f;
      }

      float drawW = slotW * scale;
      float drawH = slotH * scale;
      float drawX = monsterX - (drawW - slotW) / 2.0f;
      float drawY = monsterY + translateY - (drawH - slotH) / 2.0f;

      render::drawCard(
        *_res, _attackingCard, drawX, drawY, drawW, drawH, true, _game.player.inventory.items, alpha
      );
    }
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

  render::drawHeroOnBoard(
    *_res,
    _hero,
    hx,
    hy,
    heroScale,
    isReady,
    isDragging,
    _game.player.health.current,
    _game.player.health.max,
    _game.player.shield.value
  );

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
  info.snapping = _snapping;
  info.cardDying = _cardDying;
  info.monsterAttacking = _monsterAttacking;
  info.delaying = _isDelaying;
  info.hoveredCol = _hoveredCol;
  info.hoverValid = _hoverValid;
  info.dyingRow = _dyingRow;
  info.dyingCol = _dyingCol;
  info.attackingRow = _attackingRow;
  info.attackingCol = _attackingCol;
  info.delayTimer = _delayTimer;
  info.snapTimer = _snapTimer;
  info.deathTimer = _deathTimer;
  info.attackTimer = _attackTimer;
  info.effectCount = _game.effects.size();
  info.dragPosition = _dragPosition;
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
  _snapping = false;
  _cardDying = false;
  _monsterAttacking = false;
  _isDelaying = false;
  _delayTimer = 0.0f;
  _snapTimer = 0.0f;
  _deathTimer = 0.0f;
  _attackTimer = 0.0f;
  _hoveredCol = -1;
  _hoverValid = false;
  _dyingRow = -1;
  _dyingCol = -1;
  _attackingRow = -1;
  _attackingCol = -1;
  _dragPosition = {0, 0};
  _snapStart = {0, 0};
  _snapEnd = {0, 0};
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
