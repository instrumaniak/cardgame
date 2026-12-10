#pragma once

#include "core/types.h"

#include <array>
#include <memory>

namespace game {

class ResourceManager;
class Layout;
class ScreenManager;

class Screen {
protected:
  // Lab mouse capture (tools builds): when the debug panel owns the
  // pointer, screens must not start drags/clicks. Always false in
  // shipping builds (nobody sets it).
  bool _inputCapturedByLab = false;

  ResourceManager* _res = nullptr;
  Layout* _layout = nullptr;
  ScreenManager* _screenManager = nullptr;

public:
  virtual ~Screen() = default;

  virtual ScreenID id() const = 0;
  virtual void onEnter() {}
  virtual void onExit() {}
  virtual void update(float dt) = 0;
  virtual void draw() = 0;
  virtual void setSelectedHero(const Hero&) {}
  // Color used to clear the window outside the letterboxed canvas, so bars
  // on taller/wider displays blend into the screen background (T040).
  virtual Color backgroundColor() const {
    return BLACK;
  }

  void setInputCapturedByLab(bool captured) {
    _inputCapturedByLab = captured;
  }

  void setResources(ResourceManager* res, Layout* layout, ScreenManager* sm) {
    _res = res;
    _layout = layout;
    _screenManager = sm;
  }
};

class ScreenManager {
  std::array<std::unique_ptr<Screen>, 4> _screens;
  Screen* _current = nullptr;
  Screen* _next = nullptr;

  // Fade transitions (T044): web .screen transition is opacity 0.5s
  // out-in. FadeOut freezes the outgoing screen under a coverage
  // rect; at full cover the swap (+onEnter) happens, then FadeIn
  // uncovers the incoming screen while it updates.
  enum class FadePhase { None, FadeOut, FadeIn };
  FadePhase _fadePhase = FadePhase::None;
  ScreenID _pending = ScreenID::Home;
  bool _hasPending = false;
  float _fadeTimer = 0.0f;

  void performSwitch(ScreenID id);

public:
  void init(ResourceManager& res, Layout& layout);
  void switchTo(ScreenID id);
  void update(float dt);
  void draw();
  ScreenID currentId() const;
  Color currentBackgroundColor() const;
  Screen* getScreen(ScreenID id);
  void setSelectedHero(ScreenID id, const Hero& hero);
  bool isTransitioning() const {
    return _fadePhase != FadePhase::None;
  }
};

} // namespace game
