// src/screens/lose_screen.h — Defeat screen: shows results and handles play again / main menu
#pragma once

#include "core/screen.h"
#include "core/types.h"

namespace game {

class LoseScreen : public Screen {
  Hero _hero;
  Account _account;
  int _goldEarned = 0;
  int _score = 0;
  bool _credited = false;
  Button _primaryBtn;
  Button _mainMenuBtn;

public:
  ScreenID id() const override;
  void onEnter() override;
  void update(float dt) override;
  void draw() override;

  void setResult(const Hero& hero, const Account& account, int goldEarned, int score);
};

} // namespace game
