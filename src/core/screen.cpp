// src/core/screen.cpp — Screen base implementation and ScreenManager state transitions
#include "core/screen.h"

#include "core/resource.h"
#include "screens/game_screen.h"
#include "screens/home_screen.h"
#include "screens/lose_screen.h"
#include "screens/win_screen.h"

#include <memory>

namespace game {

namespace {

constexpr std::size_t screenIndex(ScreenID id) {
  return static_cast<std::size_t>(id);
}

} // namespace

void ScreenManager::init(ResourceManager& res, Layout& layout) {
  auto home = std::make_unique<HomeScreen>();
  home->setResources(&res, &layout, this);
  _screens[screenIndex(ScreenID::Home)] = std::move(home);

  auto game = std::make_unique<GameScreen>();
  game->setResources(&res, &layout, this);
  _screens[screenIndex(ScreenID::Game)] = std::move(game);

  auto win = std::make_unique<WinScreen>();
  win->setResources(&res, &layout, this);
  _screens[screenIndex(ScreenID::Win)] = std::move(win);

  auto lose = std::make_unique<LoseScreen>();
  lose->setResources(&res, &layout, this);
  _screens[screenIndex(ScreenID::Lose)] = std::move(lose);

  _current = nullptr;
  _next = nullptr;
}

void ScreenManager::switchTo(ScreenID id) {
  _next = _screens[screenIndex(id)].get();
}

void ScreenManager::update(float dt) {
  if (_current != _next) {
    if (_current != nullptr) {
      _current->onExit();
    }

    _current = _next;

    if (_current != nullptr) {
      _current->onEnter();
    }
  }

  if (_current != nullptr) {
    _current->update(dt);
  }
}

void ScreenManager::draw() {
  if (_current != nullptr) {
    _current->draw();
  }
}

ScreenID ScreenManager::currentId() const {
  if (_current != nullptr) {
    return _current->id();
  }

  return ScreenID::Home;
}

Color ScreenManager::currentBackgroundColor() const {
  if (_current != nullptr) {
    return _current->backgroundColor();
  }

  return BLACK;
}

Screen* ScreenManager::getScreen(ScreenID id) {
  return _screens[screenIndex(id)].get();
}

void ScreenManager::setSelectedHero(ScreenID id, const Hero& hero) {
  _screens[screenIndex(id)]->setSelectedHero(hero);
}

} // namespace game
