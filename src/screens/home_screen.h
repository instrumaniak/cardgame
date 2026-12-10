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
  data::HeroRegistry _heroReg;
  float _pulseTime = 0.0f;

  // Drag-and-drop state
  bool _dragging = false;
  Vector2 _dragOffset = {0, 0};
  Vector2 _dragPosition = {0, 0};
  int _dragSourceIndex = -1;
  bool _dropSlotHover = false;

  // Release animations (T044): after mouse-up the ghost tweens either
  // onto the drop slot (then the game starts) or back to its grid
  // home. _dragging is false during these; input is locked.
  enum class ReleasePhase { None, SnapToDrop, SnapBack };
  ReleasePhase _releasePhase = ReleasePhase::None;
  float _releaseTimer = 0.0f;
  Vector2 _releaseFrom = {0, 0};
  Vector2 _releaseTo = {0, 0};
  float _releaseFromScale = 1.0f;
  float _releaseToScale = 1.0f;
  bool _startRequested = false;
  static constexpr float RELEASE_DURATION = 0.5f; // web .hero transition

  Vector2 releasePosition(float& scaleOut) const;
  void beginRelease(ReleasePhase phase, Vector2 to, float toScale);

public:
  ScreenID id() const override;
  void onEnter() override;
  void update(float dt) override;
  void draw() override;
  Color backgroundColor() const override;

private:
  void buildHeroGrid();
  void handleClick(Vector2 mousePos);
  void handleDragStart(Vector2 mousePos);
  void handleDragMove(Vector2 mousePos);
  void handleDragEnd(Vector2 mousePos);
};

} // namespace game
