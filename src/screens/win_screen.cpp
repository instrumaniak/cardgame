// src/screens/win_screen.cpp — Victory screen implementation
#include "screens/win_screen.h"

#include "core/constants.h"
#include "core/persistence.h"
#include "input/input.h"
#include "logic/account.h"
#include "raylib.h"
#include "render/overlay.h"

namespace game {

ScreenID WinScreen::id() const {
  return ScreenID::Win;
}

void WinScreen::setResult(const Hero& hero, const Account& account, int goldEarned, int score) {
  _hero = hero;
  _account = account;
  _goldEarned = goldEarned;
  _score = score;
  _credited = false;
}

void WinScreen::onEnter() {
  if (!_credited) {
    _credited = true;
    logic::addGold(_account, _goldEarned);

    if (!checkedSaveAccount(_account)) {
      // Session-only until a later checkpoint succeeds; never claim persisted.
      TraceLog(LOG_ERROR, "SAVE: win gold not saved; session-only");
    }
  }

  _primaryBtn.text = "Play Again";
  _primaryBtn.hovered = false;
  _mainMenuBtn.text = "Main Menu";
  _mainMenuBtn.hovered = false;
  // Bounds before the first update's hit-test (overlay draw recomputes the
  // same values every frame, so they can never diverge).
  if (_res) {
    render::layoutOverlayButtons(
      *_res,
      "Victory!",
      _primaryBtn,
      _mainMenuBtn,
      static_cast<float>(DESIGN_WIDTH),
      static_cast<float>(DESIGN_HEIGHT)
    );
  }
}

void WinScreen::update(float dt) {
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

void WinScreen::draw() {
  if (!_res) {
    return;
  }

  ClearBackground(BLACK);

  int totalGold = _account.gold;
  render::drawWinOverlay(
    *_res,
    _hero.name,
    _goldEarned,
    totalGold,
    _score,
    _primaryBtn,
    _mainMenuBtn,
    static_cast<float>(DESIGN_WIDTH),
    static_cast<float>(DESIGN_HEIGHT)
  );
}

} // namespace game
