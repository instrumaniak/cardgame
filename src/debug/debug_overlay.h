// src/debug/debug_overlay.h — Custom raylib HUD inspector (T039 slice a)
// Development-only (CARDGAME_DEBUG_TOOLS, desktop). Zero-dependency HUD per
// the Amendment Phase-0 choice; the pinned ImGui 1.92.7 row is deferred
// until live widget editing is committed scope (see docs/cardgame-lab.md).
// Drawn in virtual 540x960 space inside the render texture; mouse capture
// is reported to GameScreen so panel clicks never start a drag.
#pragma once

#include "core/layout.h"
#include "core/resource.h"
#include "core/screen.h"
#include "core/types.h"
#include "debug/hot_reload.h"
#include "screens/game_screen.h"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace game::debug {

struct FrameStats {
  static constexpr size_t kCapacity = 600;
  std::array<float, kCapacity> busyMs{};
  size_t count = 0;
  size_t head = 0;

  void record(float ms);
  // Percentile over recorded samples (0 when empty). p in [0,1].
  float percentile(float p) const;
  float worst() const;
  // All HUD percentiles from ONE sorted copy (called every frame visible).
  void percentiles(float& p50, float& p95, float& p99, float& worstOut) const;
};

class DebugOverlay {
public:
  bool visible = false;
  bool revealHidden = false;
  FrameStats stats;
  PollingWatcher watcher;
  bool screenshotRequested = false;
  bool reloadRequested = false;
  bool dumpRequested = false;
  bool regenerateRequested = false;
  std::string lastMessage;
  long long frameCounter = 0;

  void initWatcher(const std::vector<std::string>& paths);
  // F3 toggles. When visible: F4 screenshot, F6 reveal hidden, F7 dump
  // state JSON, F8 reload data+assets, F9 regenerate with seed 42.
  void handleKeys();
  std::vector<std::string> pollReloads(double nowSeconds);
  // Must run after EndTextureMode: captures the 540x960 render target with
  // the required vertical flip (LoadImageFromTexture is bottom-up).
  void processScreenshot(const Layout& layout, ScreenID screen);
  void draw(
    const ScreenManager& screens,
    const GameScreen* game,
    const ResourceManager& res,
    const Layout& layout
  );
  bool wantsCaptureMouse(const Layout& layout) const;
  void recordBusy(float ms) {
    stats.record(ms);
    ++frameCounter;
  }
  Rectangle panelRect() const;

private:
  void drawLine(Font& font, const std::string& text, float x, float& y, Color color) const;
};

} // namespace game::debug
