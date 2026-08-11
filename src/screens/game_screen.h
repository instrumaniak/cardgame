// src/screens/game_screen.h — Game screen: full gameplay loop orchestrator
#pragma once

#include "core/components.h"
#include "core/entities.h"
#include "core/screen.h"
#include "core/types.h"
#include "data/game_data.h"

#include <random>

namespace game {

class GameScreen : public Screen {
  GameState _game;
  Hero _hero;
  Account _account;
  std::mt19937 _rng;
  float _delayTimer = 0.0f;
  bool _isDelaying = false;
  data::AllRegistries _regs;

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

private:
  void initGameState();
  void generateBoard();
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
