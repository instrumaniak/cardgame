// src/screens/lose_screen.cpp — Defeat screen implementation
#include "screens/lose_screen.h"

#include "core/constants.h"
#include "core/persistence.h"
#include "input/input.h"
#include "logic/account.h"
#include "raylib.h"
#include "render/overlay.h"

namespace game {

ScreenID LoseScreen::id() const {
  return ScreenID::Lose;
}

void LoseScreen::setResult(const Hero& hero, const Account& account, int goldEarned, int score) {
  _hero = hero;
  _account = account;
  _goldEarned = goldEarned;
  _score = score;
  _credited = false;
}

void LoseScreen::onEnter() {
  if (!_credited) {
    _credited = true;
    int halfGold = _goldEarned / 2;
    logic::addGold(_account, halfGold);

    if (!checkedSaveAccount(_account)) {
      TraceLog(LOG_ERROR, "SAVE: lose gold not saved; session-only");
    }
  }

  _primaryBtn.text = "Play Again";
  _primaryBtn.hovered = false;
  _mainMenuBtn.text = "Main Menu";
  _mainMenuBtn.hovered = false;
  if (_res) {
    render::layoutOverlayButtons(
      *_res,
      "Defeat",
      _primaryBtn,
      _mainMenuBtn,
      static_cast<float>(DESIGN_WIDTH),
      static_cast<float>(DESIGN_HEIGHT)
    );
  }
}

void LoseScreen::update(float dt) {
  (void)dt;

  if (!_layout) {
    return;
  }

  Vector2 mousePos = virtualMousePosition(*_layout);

  _primaryBtn.hovered = CheckCollisionPointRec(mousePos, _primaryBtn.bounds);
  _mainMenuBtn.hovered = CheckCollisionPointRec(mousePos, _mainMenuBtn.bounds);

#ifdef CARDGAME_DEBUG_TOOLS
  if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && !_inputCapturedByLab) {
#else
  if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
#endif
    if (CheckCollisionPointRec(mousePos, _primaryBtn.bounds)) {
      _screenManager->switchTo(ScreenID::Game);
    } else if (CheckCollisionPointRec(mousePos, _mainMenuBtn.bounds)) {
      _screenManager->switchTo(ScreenID::Home);
    }
  }
}

void LoseScreen::draw() {
  if (!_res) {
    return;
  }

  ClearBackground(BLACK);

  int halfGold = _goldEarned / 2;
  int totalGold = _account.gold;
  render::drawLoseOverlay(
    *_res,
    _hero.name,
    halfGold,
    totalGold,
    _score,
    _primaryBtn,
    _mainMenuBtn,
    static_cast<float>(DESIGN_WIDTH),
    static_cast<float>(DESIGN_HEIGHT)
  );
}

} // namespace game
