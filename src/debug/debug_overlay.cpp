// src/debug/debug_overlay.cpp — Custom raylib HUD inspector implementation
#include "debug/debug_overlay.h"

#include "core/constants.h"
#include "core/res_keys.h"
#include "input/input.h"
#include "logic/combat.h"
#include "logic/fog.h"
#include "logic/items.h"
#include "logic/trace.h"
#include "raylib.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <sstream>

namespace game::debug {

namespace {

const char* screenName(ScreenID id) {
  switch (id) {
  case ScreenID::Home:
    return "home";
  case ScreenID::Game:
    return "game";
  case ScreenID::Win:
    return "win";
  case ScreenID::Lose:
    return "lose";
  }
  return "?";
}

const char* statusName(GameStatus status) {
  switch (status) {
  case GameStatus::NotStarted:
    return "not_started";
  case GameStatus::NotReady:
    return "not_ready";
  case GameStatus::Ready:
    return "ready";
  case GameStatus::HeroDrop:
    return "hero_drop";
  case GameStatus::MonsterAttack:
    return "monster_attack";
  case GameStatus::Win:
    return "win";
  case GameStatus::Lose:
    return "lose";
  }
  return "?";
}

std::string cardTypeShort(CardType type) {
  switch (type) {
  case CardType::Monster:
    return "MON";
  case CardType::Shield:
    return "SHD";
  case CardType::Heal:
    return "HEAL";
  case CardType::Gold:
    return "GLD";
  case CardType::Item:
    return "ITEM";
  case CardType::Drop:
    return "DROP";
  case CardType::Place:
    return "PLACE";
  case CardType::Biome:
    return "BIOME";
  case CardType::EndCard:
    return "END";
  }
  return "?";
}

std::string fmt(const char* format, ...) {
  char buffer[512];
  va_list args;
  va_start(args, format);
  std::vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  return buffer;
}

} // anonymous namespace

void FrameStats::record(float ms) {
  busyMs[head] = ms;
  head = (head + 1) % kCapacity;
  if (count < kCapacity) {
    ++count;
  }
}

float FrameStats::percentile(float p) const {
  if (count == 0) {
    return 0.0f;
  }
  std::vector<float> sorted(busyMs.begin(), busyMs.begin() + static_cast<long>(count));
  std::sort(sorted.begin(), sorted.end());
  size_t idx = static_cast<size_t>(p * static_cast<float>(sorted.size() - 1));
  return sorted[idx];
}

float FrameStats::worst() const {
  return percentile(1.0f);
}

void FrameStats::percentiles(float& p50, float& p95, float& p99, float& worstOut) const {
  if (count == 0) {
    p50 = p95 = p99 = worstOut = 0.0f;
    return;
  }
  std::vector<float> sorted(busyMs.begin(), busyMs.begin() + static_cast<long>(count));
  std::sort(sorted.begin(), sorted.end());
  auto at = [&sorted](float p) {
    size_t idx = static_cast<size_t>(p * static_cast<float>(sorted.size() - 1));
    return sorted[idx];
  };
  p50 = at(0.5f);
  p95 = at(0.95f);
  p99 = at(0.99f);
  worstOut = sorted.back();
}

void DebugOverlay::initWatcher(const std::vector<std::string>& paths) {
  for (const auto& path : paths) {
    watcher.watch(path);
  }
}

void DebugOverlay::handleKeys() {
  // Drain the raylib key-press queue instead of IsKeyPressed: an instant
  // tap (press+release inside one PollInputEvents batch, e.g. XTEST input)
  // never produces a state edge, but the press is still queued.
  int key = 0;
  while ((key = GetKeyPressed()) != 0) {
    if (key == KEY_F3) {
      visible = !visible;
      lastMessage = visible ? "lab visible" : "lab hidden";
      continue;
    }
    if (!visible) {
      continue;
    }
    switch (key) {
    case KEY_F4:
      screenshotRequested = true;
      break;
    case KEY_F6:
      revealHidden = !revealHidden;
      break;
    case KEY_F7:
      dumpRequested = true;
      break;
    case KEY_F8:
      reloadRequested = true;
      break;
    case KEY_F9:
      regenerateRequested = true;
      break;
    default:
      break;
    }
  }
}

std::vector<std::string> DebugOverlay::pollReloads(double nowSeconds) {
  return watcher.poll(nowSeconds);
}

Rectangle DebugOverlay::panelRect() const {
  // Nearly full-height: the lab panel covers the game while visible
  // (F3 hides it); capture rect and drawn panel share this size.
  return {8.0f, 8.0f, 500.0f, 920.0f};
}

bool DebugOverlay::wantsCaptureMouse(const Layout& layout) const {
  if (!visible) {
    return false;
  }
  Vector2 mouse = virtualMousePosition(layout);
  return CheckCollisionPointRec(mouse, panelRect());
}

void DebugOverlay::processScreenshot(const Layout& layout, ScreenID screen) {
  if (!screenshotRequested) {
    return;
  }
  screenshotRequested = false;
  std::error_code ec;
  std::filesystem::create_directories("build/debug", ec);
  if (ec) {
    lastMessage = "screenshot failed: cannot create build/debug";
    return;
  }
  Image image = LoadImageFromTexture(layout.renderTexture.texture);
  if (image.data == nullptr) {
    lastMessage = "screenshot failed: no image";
    return;
  }
  ImageFlipVertical(&image); // render-target pixels are bottom-up
  std::string path = fmt("build/debug/screenshot-%s-f%lld.png", screenName(screen), frameCounter);
  bool exported = ExportImage(image, path.c_str());
  UnloadImage(image);
  lastMessage = exported ? ("screenshot " + path) : "screenshot failed";
}

void DebugOverlay::drawLine(
  Font& font, const std::string& text, float x, float& y, Color color
) const {
  const float maxWidth = panelRect().width - 24.0f;
  std::string shown = text;
  if (MeasureTextEx(font, text.c_str(), 17.0f, 0.0f).x > maxWidth) {
    // Ellipsize to the panel width so no line escapes the capture rect.
    size_t lo = 0;
    size_t hi = text.size();
    while (lo < hi) {
      size_t mid = (lo + hi + 1) / 2;
      std::string candidate = text.substr(0, mid) + "..";
      if (MeasureTextEx(font, candidate.c_str(), 17.0f, 0.0f).x <= maxWidth) {
        lo = mid;
      } else {
        hi = mid - 1;
      }
    }
    shown = text.substr(0, lo) + "..";
  }
  DrawTextEx(font, shown.c_str(), {x, y}, 17.0f, 0.0f, color);
  y += 20.0f;
}

void DebugOverlay::draw(
  const ScreenManager& screens,
  const GameScreen* game,
  const ResourceManager& res,
  const Layout& layout
) {
  (void)layout;
  if (!visible) {
    return;
  }
  Rectangle panel = panelRect();
  DrawRectangleRec(panel, Fade(BLACK, 0.82f));
  DrawRectangleLinesEx(panel, 2.0f, GOLD);

  Font font = res.fnt(std::string(FntKeys::AlegreyaRegular));
  if (font.glyphCount <= 0) {
    font = GetFontDefault();
  }
  float x = panel.x + 10.0f;
  float y = panel.y + 8.0f;
  const Color title = GOLD;
  const Color normal = WHITE;
  const Color dim = Fade(WHITE, 0.75f);

  drawLine(font, "CARDGAME LAB  (F3 hide)", x, y, title);
  float p50 = 0.0f;
  float p95 = 0.0f;
  float p99 = 0.0f;
  float worstBusy = 0.0f;
  stats.percentiles(p50, p95, p99, worstBusy);
  drawLine(
    font,
    fmt(
      "screen %s frame %lld fps %d busy p50 %.2f p95 %.2f p99 %.2f worst %.2f ms",
      screenName(screens.currentId()),
      frameCounter,
      GetFPS(),
      p50,
      p95,
      p99,
      worstBusy
    ),
    x,
    y,
    normal
  );
  Vector2 mouse = virtualMousePosition(layout);
  drawLine(
    font,
    fmt("mouse virtual %.0f,%.0f reveal=%s", mouse.x, mouse.y, revealHidden ? "on" : "off"),
    x,
    y,
    dim
  );
  if (!lastMessage.empty()) {
    drawLine(font, lastMessage, x, y, SKYBLUE);
  }

  if (!game) {
    drawLine(font, "(game state unavailable on this screen)", x, y, dim);
    return;
  }

  const GameState& state = game->debugState();
  logic::PlayerSummary summary = logic::summarizePlayer(state);
  drawLine(
    font,
    fmt(
      "hero %s lvl %d row %d col %d status %s score %d",
      summary.heroSlug.c_str(),
      summary.currentLevel,
      summary.currentRow,
      summary.currentCol,
      statusName(summary.status),
      game->debugScore()
    ),
    x,
    y,
    normal
  );
  drawLine(
    font,
    fmt(
      "hp %d/%d effMax %d shield %d gold %d earned %d athelas %d",
      summary.hp,
      summary.effectiveMaxHp,
      summary.effectiveMaxHp,
      summary.shield,
      summary.gold,
      state.goldEarned,
      summary.athelasUsed ? 1 : 0
    ),
    x,
    y,
    normal
  );
  drawLine(
    font,
    fmt(
      "biome %s inChest %d %s rowsHidden %d mods mon%+d heal%+d shd%+d",
      state.currentBiome.c_str(),
      summary.inChest ? 1 : 0,
      summary.chestType.c_str(),
      logic::getNbRowsHidden(state.player.inventory.items),
      logic::getMonsterCardModifier(state.player.inventory.items),
      logic::getHealCardModifier(state.player.inventory.items),
      logic::getShieldCardModifier(state.player.inventory.items)
    ),
    x,
    y,
    dim
  );
  {
    std::map<std::string, int> counts;
    for (const auto& slug : summary.inventorySlugs) {
      counts[slug] += 1;
    }
    std::string line = "inv:";
    for (const auto& [slug, count] : counts) {
      line += " " + slug;
      if (count > 1) {
        line += "x" + std::to_string(count);
      }
    }
    drawLine(font, line, x, y, normal);
  }
  drawLine(
    font,
    fmt(
      "activeCfg rows %d mon %d/%d/%d/%d/%d cpr %d/%d/%d mv %zu",
      game->debugActiveLevelConfig().rows,
      game->debugActiveLevelConfig().monsterRate,
      game->debugActiveLevelConfig().shieldRate,
      game->debugActiveLevelConfig().healRate,
      game->debugActiveLevelConfig().goldRate,
      game->debugActiveLevelConfig().itemRate,
      game->debugActiveLevelConfig().cardsPerRow[0],
      game->debugActiveLevelConfig().cardsPerRow[1],
      game->debugActiveLevelConfig().cardsPerRow[2],
      game->debugActiveLevelConfig().monsterValues.size()
    ),
    x,
    y,
    dim
  );

  DebugAnimationInfo anim = game->debugAnimationInfo();
  drawLine(
    font,
    fmt(
      "anim drag %d snap %d dying %d attacking %d delay %.2f hover %d/%d effects %zu",
      anim.dragging ? 1 : 0,
      anim.snapping ? 1 : 0,
      anim.cardDying ? 1 : 0,
      anim.monsterAttacking ? 1 : 0,
      anim.delayTimer,
      anim.hoveredCol,
      anim.hoverValid ? 1 : 0,
      anim.effectCount
    ),
    x,
    y,
    dim
  );

  if (const logic::TurnTrace* trace = game->debugLastTrace()) {
    const CardEffect& e = trace->effect;
    drawLine(
      font,
      fmt(
        "last (%d,%d) %s v%d dmg %d hpDmg %d shAbs %d shRem %d heal %d gold %d shGain %d atk %d",
        trace->row,
        trace->col,
        cardTypeShort(trace->card.cardType).c_str(),
        trace->card.value,
        e.damage,
        e.hpDamage,
        e.shieldAbsorbed,
        e.shieldRemaining,
        e.healed,
        e.goldEarned,
        e.shieldGained,
        e.monsterAttacked ? 1 : 0
      ),
      x,
      y,
      normal
    );
    if (!e.message.empty()) {
      drawLine(font, "msg: " + e.message, x, y, dim);
    }
  }

  // Compact full-board listing (all rows, fog ignored: this is the inspector).
  drawLine(font, "board (r:c TYPEv state):", x, y, title);
  for (int row = 0; row < static_cast<int>(state.board.size()); ++row) {
    std::string line = fmt("r%02d:", row);
    for (int col = 0; col < static_cast<int>(state.board[row].size()); ++col) {
      const CardSlot& slot = state.board[row][col];
      if (isEmptySlot(slot)) {
        line += " ---";
      } else {
        line += fmt(
          " %s%d%s",
          cardTypeShort(slot.card.cardType).c_str(),
          slot.card.value,
          slot.consumed ? "*" : ""
        );
      }
    }
    if (
      logic::rowFog(row, state.currentRow, logic::getNbRowsHidden(state.player.inventory.items))
    ) {
      line += " [fog]";
    }
    drawLine(font, line, x, y, dim);
    if (y > panel.y + panel.height - 90.0f) {
      drawLine(font, "... (more rows below panel)", x, y, dim);
      break;
    }
  }

  drawLine(
    font,
    fmt(
      "assets tex %zu snd %zu fnt %zu failures %zu missing %zu",
      res.textureKeys().size(),
      res.soundKeys().size(),
      res.fontKeys().size(),
      res.failures().size(),
      res.missingLookups().size()
    ),
    x,
    y,
    dim
  );
  for (const auto& failure : res.failures()) {
    if (y > panel.y + panel.height - 30.0f) {
      break;
    }
    drawLine(font, "FAIL " + failure.kind + ":" + failure.key + " " + failure.detail, x, y, RED);
  }
  drawLine(font, "keys F4 shot F6 reveal F7 dump F8 reload F9 regen42", x, y, title);
}

} // namespace game::debug
