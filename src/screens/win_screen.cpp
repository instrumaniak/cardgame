// src/screens/win_screen.cpp — Victory screen implementation
#include "screens/win_screen.h"

#include "core/constants.h"
#include "core/persistence.h"
#include "input/input.h"
#include "logic/account.h"
#include "raylib.h"
#include "render/overlay.h"

namespace game {

namespace {

constexpr float BTN_WIDTH = 160.0f;
constexpr float BTN_HEIGHT = 40.0f;
constexpr float BTN_GAP = 20.0f;

void initButtonBounds(Button& primary, Button& mainMenu) {
  float totalBtnWidth = BTN_WIDTH * 2 + BTN_GAP;
  float btnX = (DESIGN_WIDTH - totalBtnWidth) / 2.0f;
  float btnY = DESIGN_HEIGHT * 0.65f;
  primary.bounds = {btnX, btnY, BTN_WIDTH, BTN_HEIGHT};
  mainMenu.bounds = {btnX + BTN_WIDTH + BTN_GAP, btnY, BTN_WIDTH, BTN_HEIGHT};
}

} // anonymous namespace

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
  initButtonBounds(_primaryBtn, _mainMenuBtn);
}

void WinScreen::update(float dt) {
  (void)dt;

  if (!_layout) {
    return;
  }

  Vector2 mousePos = virtualMousePosition(*_layout);

  _primaryBtn.hovered = CheckCollisionPointRec(mousePos, _primaryBtn.bounds);
  _mainMenuBtn.hovered = CheckCollisionPointRec(mousePos, _mainMenuBtn.bounds);

  if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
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
