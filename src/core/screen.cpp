// src/core/screen.cpp — Screen base implementation and ScreenManager state transitions
#include "core/screen.h"

#include "anim/easing.h"
#include "core/constants.h"
#include "core/resource.h"
#include "screens/game_screen.h"
#include "screens/home_screen.h"
#include "screens/lose_screen.h"
#include "screens/win_screen.h"

#include <algorithm>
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

void ScreenManager::performSwitch(ScreenID id) {
  Screen* target = _screens[screenIndex(id)].get();
  if (_current != nullptr) {
    _current->onExit();
  }
  _current = target;
  _next = target;
  if (_current != nullptr) {
    _current->onEnter();
  }
}

void ScreenManager::switchTo(ScreenID id) {
  if (_current == nullptr) {
    // Initial screen (main.cpp): immediate, no fade from nothing.
    _next = _screens[screenIndex(id)].get();
    return;
  }
  if (_fadePhase != FadePhase::None) {
    // Retarget mid-transition; honoured at the next phase boundary.
    _pending = id;
    _hasPending = true;
    return;
  }
  if (_screens[screenIndex(id)].get() == _current) {
    return;
  }
  _pending = id;
  _hasPending = true;
  _fadePhase = FadePhase::FadeOut;
  _fadeTimer = 0.0f;
}

void ScreenManager::update(float dt) {
  if (_fadePhase == FadePhase::FadeOut) {
    _fadeTimer += dt;
    if (_fadeTimer < SCREEN_FADE_DURATION) {
      return; // outgoing screen frozen under the fade
    }
    performSwitch(_pending);
    _hasPending = false;
    _fadePhase = FadePhase::FadeIn;
    _fadeTimer = 0.0f;
  } else if (_fadePhase == FadePhase::FadeIn) {
    _fadeTimer += dt;
    if (_fadeTimer >= SCREEN_FADE_DURATION) {
      _fadePhase = FadePhase::None;
      _fadeTimer = 0.0f;
      if (_hasPending && _screens[screenIndex(_pending)].get() != _current) {
        _fadePhase = FadePhase::FadeOut;
        _fadeTimer = 0.0f;
        return;
      }
      _hasPending = false;
    }
  } else if (_current != _next) {
    // Initial switch only (later switches go through the fade).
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
  if (_fadePhase != FadePhase::None) {
    float t = std::clamp(_fadeTimer / SCREEN_FADE_DURATION, 0.0f, 1.0f);
    float eased = anim::easeOutQuart(t);
    float alpha = _fadePhase == FadePhase::FadeOut ? eased : 1.0f - eased;
    if (alpha > 0.0f) {
      DrawRectangleRec(
        {0, 0, static_cast<float>(DESIGN_WIDTH), static_cast<float>(DESIGN_HEIGHT)},
        Fade(currentBackgroundColor(), alpha)
      );
    }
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
