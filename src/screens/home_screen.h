// src/screens/home_screen.h — Home screen: hero selection, account, game start
#pragma once

#include "core/screen.h"
#include "core/types.h"
#include "data/game_data.h"

#include <vector>

namespace game {

class HomeScreen : public Screen {
  Account _account;
  std::vector<Hero> _heroes;
  int _selectedIndex = -1;
  Button _startButton;
  data::HeroRegistry _heroReg;
  float _pulseTime = 0.0f;

  // Drag-and-drop state
  bool _dragging = false;
  Vector2 _dragOffset = {0, 0};
  Vector2 _dragPosition = {0, 0};
  int _dragSourceIndex = -1;
  bool _dropSlotHover = false;

public:
  ScreenID id() const override;
  void onEnter() override;
  void update(float dt) override;
  void draw() override;

private:
  void recalcLayout();
  void buildHeroGrid();
  void handleClick(Vector2 mousePos);
  void handleDragStart(Vector2 mousePos);
  void handleDragMove(Vector2 mousePos);
  void handleDragEnd(Vector2 mousePos);
};

} // namespace game
