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
#include "render/hero_draw.h"
#include "render/hero_panel.h"
#include "render/hud_draw.h"
#include "render/map_draw.h"
#include "screens/lose_screen.h"
#include "screens/win_screen.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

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

  _delayTimer = 0.0f;
  _isDelaying = false;
  _dragging = false;
  _snapping = false;
  _cardDying = false;
  _monsterAttacking = false;

  initGameState();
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
  } else {
    config = logic::getLevelConfig(_game.currentLevel);
  }

  auto biomes = logic::getAvailableBiomes(_game.currentLevel, _game.visitedBiomes);
  auto result = logic::generateBoard(config, _game.currentLevel, biomes, _rng);

  _game.board = std::move(result.slots);
  _game.currentBiome = result.biome;
  _game.currentRow = 0;
  _game.currentCol = 1;

  data::enrichBoard(_game.board, _regs.cards, _regs.items, _game.currentBiome);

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

    CardEffect effect = logic::playCard(_game, row, col, _rng);
    // A slain monster is replaced by loot, which may itself be a monster with
    // no sprite data. Re-enrich so every visible card has art.
    data::enrichBoard(_game.board, _regs.cards, _regs.items, _game.currentBiome);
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

  render::drawBoard(
    *_res,
    _game.board,
    _game.currentRow,
    BOARD_X,
    BOARD_ACTIVE_ROW_Y,
    _game.player.inventory.items,
    _hoveredCol,
    _hoverValid
  );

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

      render::drawCard(*_res, _attackingCard, drawX, drawY, drawW, drawH, true, alpha);
    }
  }

  // Map before hero: a dragged hero (1.25x) paints over the rail instead of
  // under it; residual overlap at the last column is accepted cosmetic.
  render::drawMap(
    *_res, _game.board, _game.currentRow, MAP_X, MENU_BAR_H, MAP_WIDTH, DESIGN_HEIGHT - MENU_BAR_H
  );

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

} // namespace game
