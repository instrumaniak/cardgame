// src/screens/home_screen.cpp — Home screen implementation
#include "screens/home_screen.h"

#include "core/colors.h"
#include "core/constants.h"
#include "core/paths.h"
#include "core/persistence.h"
#include "core/sfx.h"
#include "core/typography.h"
#include "data/game_data.h"
#include "input/input.h"
#include "logic/account.h"
#include "raylib.h"
#include "render/menu_draw.h"

namespace game {

namespace {

constexpr float CLICK_PAD = 4.0f;

std::string slugToDisplayName(const std::string& slug) {
  std::string result;
  bool capitalizeNext = true;
  for (char c : slug) {
    if (c == '-') {
      result += ' ';
      capitalizeNext = true;
    } else if (capitalizeNext) {
      result += static_cast<char>(toupper(static_cast<unsigned char>(c)));
      capitalizeNext = false;
    } else {
      result += c;
    }
  }
  return result;
}

} // anonymous namespace

ScreenID HomeScreen::id() const {
  return ScreenID::Home;
}

void HomeScreen::onEnter() {
  // Checked loader: Missing → default; Valid → saved; Empty/Invalid/Partial/
  // ReadError → session-only default, original preserved (never overwritten).
  _account = loadOrCreateAccount();

  {
    data::DataDiagnostics heroDiagnostics;
    if (!_heroReg.loadFromJsonStrict(
          data::readFile(assetPath("assets/data/heroes.json")),
          heroDiagnostics,
          "assets/data/heroes.json"
        )) {
      for (const auto& error : heroDiagnostics.errors) {
        TraceLog(LOG_WARNING, "DATA: %s", error.c_str());
      }
    }
  }

  _selectedIndex = -1;
  _pulseTime = 0.0f;
  _dragging = false;
  _dragSourceIndex = -1;
  _dropSlotHover = false;

  buildHeroGrid();
}

Color HomeScreen::backgroundColor() const {
  return Colors::HomeBg;
}

void HomeScreen::update(float dt) {
  if (!_layout) {
    return;
  }

  _pulseTime += dt;

  Vector2 mousePos = virtualMousePosition(*_layout);

  if (_dragging) {
    handleDragMove(mousePos);
    if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
      handleDragEnd(mousePos);
    }
  } else {
    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
      handleDragStart(mousePos);
    }
  }
}

void HomeScreen::draw() {
  if (!_res) {
    return;
  }

  ClearBackground(Colors::HomeBg);

  render::drawMenuBar(*_res, DESIGN_WIDTH, _account.gold);
  render::drawHomeTitle(*_res, DESIGN_WIDTH);

  const Hero* selectedHeroPtr =
    (_selectedIndex >= 0 && _selectedIndex < static_cast<int>(_heroes.size()))
      ? &_heroes[_selectedIndex]
      : nullptr;
  render::drawDropCard(
    *_res, _pulseTime, DESIGN_WIDTH, HOME_DROP_Y, selectedHeroPtr, _dropSlotHover
  );

  render::drawHeroGrid(*_res, _heroes, HOME_GRID_Y, _selectedIndex, _dragSourceIndex);

  // Below-grid area (T041): the selected hero's name + description (web
  // .hero-description), falling back to the T040 discoverability hint when
  // nothing is selected — the tap-select -> tap-drop flow has no button.
  {
    float hintY = HOME_GRID_Y + HERO_GRID_ROWS * (HOME_HERO_CARD_H + HERO_GRID_GAP) + 8.0f;
    if (selectedHeroPtr != nullptr && !selectedHeroPtr->locked) {
      Vector2 nameSize =
        render::measureText(*_res, render::TextStyle::Heading, selectedHeroPtr->name.c_str());
      render::drawText(
        *_res,
        render::TextStyle::Heading,
        selectedHeroPtr->name.c_str(),
        (DESIGN_WIDTH - nameSize.x) / 2.0f,
        hintY,
        Colors::BodyGold
      );

      const float maxWidth = DESIGN_WIDTH - 80.0f;
      float lineY = hintY + nameSize.y + 6.0f;
      const std::string& description = selectedHeroPtr->description;
      size_t start = 0;
      while (start < description.size()) {
        // Greedy word wrap, centred lines.
        size_t end = start;
        size_t lastSpace = std::string::npos;
        while (end < description.size()) {
          size_t next = description.find(' ', end);
          size_t wordEnd = next == std::string::npos ? description.size() : next;
          std::string candidate = description.substr(start, wordEnd - start);
          Vector2 size = render::measureText(*_res, render::TextStyle::Body, candidate.c_str());
          if (size.x > maxWidth && wordEnd > start) {
            break;
          }
          lastSpace = next;
          end = next == std::string::npos ? description.size() : next + 1;
          if (next == std::string::npos) {
            break;
          }
        }
        size_t lineEnd = (end >= description.size()) ? description.size() : lastSpace;
        if (lineEnd == std::string::npos || lineEnd <= start) {
          lineEnd = end;
        }
        std::string line = description.substr(start, lineEnd - start);
        Vector2 size = render::measureText(*_res, render::TextStyle::Body, line.c_str());
        render::drawText(
          *_res,
          render::TextStyle::Body,
          line.c_str(),
          (DESIGN_WIDTH - size.x) / 2.0f,
          lineY,
          Colors::BodyGold
        );
        lineY += size.y + 2.0f;
        start = lineEnd + 1;
      }
    } else {
      const char* hint = "Drag a hero onto the card, or tap a hero then tap the card";
      Vector2 hintSize = render::measureText(*_res, render::TextStyle::Label, hint);
      float hintX = (DESIGN_WIDTH - hintSize.x) / 2.0f;
      render::drawTextOutlined(
        *_res, render::TextStyle::Label, hint, hintX, hintY, Colors::BodyGold, BLACK, 1.0f
      );
    }
  }

  if (_dragging && _dragSourceIndex >= 0 && _dragSourceIndex < static_cast<int>(_heroes.size())) {
    render::drawDraggedHero(*_res, _heroes[_dragSourceIndex], _dragPosition);
  }
}

void HomeScreen::buildHeroGrid() {
  _heroes.clear();

  for (const auto& save : _account.heroes) {
    Hero hero;
    hero.slug = save.slug;

    data::HeroData heroData = _heroReg.getHero(save.slug);
    hero.name = heroData.name.empty() ? slugToDisplayName(save.slug) : heroData.name;
    hero.description = heroData.description;
    hero.lifeMax = save.lifeMax;
    hero.shield = save.shield;
    hero.cost = save.cost;
    hero.startingItems = save.bag;
    hero.spriteX = heroData.spriteX;
    hero.spriteY = heroData.spriteY;
    hero.spriteW = heroData.spriteW;
    hero.spriteH = heroData.spriteH;
    hero.locked = save.locked;
    _heroes.push_back(hero);
  }
}

void HomeScreen::handleClick(Vector2 mousePos) {
  float heroGridY = HOME_GRID_Y;
  float startX = HOME_GRID_X;

  for (int i = 0; i < HERO_GRID_ROWS * HERO_GRID_COLS; ++i) {
    if (i >= static_cast<int>(_heroes.size())) {
      break;
    }

    int col = i % HERO_GRID_COLS;
    int row = i / HERO_GRID_COLS;

    float cardX = startX + col * (HOME_HERO_CARD_W + HERO_GRID_GAP);
    float cardY = heroGridY + row * (HOME_HERO_CARD_H + HERO_GRID_GAP);

    Rectangle cardRect = {cardX, cardY, HOME_HERO_CARD_W, HOME_HERO_CARD_H};

    if (CheckCollisionPointRec(mousePos, cardRect)) {
      if (_heroes[i].locked) {
        for (auto& save : _account.heroes) {
          if (save.slug == _heroes[i].slug) {
            if (logic::unlockHero(save, _account)) {
              if (checkedSaveAccount(_account)) {
                _heroes[i].locked = false;
              } else {
                // Reload from disk (correct whether failure was pre-rename
                // with the original preserved, or post-rename); never claim
                // "saved" on failure. The `save` reference may be stale after
                // reassignment, and it is not used again in this iteration.
                _account = loadOrCreateAccount();
                buildHeroGrid();
                TraceLog(LOG_ERROR, "SAVE: hero unlock not saved; reloaded from disk");
              }
            }
            break;
          }
        }
      } else {
        _selectedIndex = i;
      }
      return;
    }
  }
}

void HomeScreen::handleDragStart(Vector2 mousePos) {
#ifdef CARDGAME_DEBUG_TOOLS
  if (_inputCapturedByLab) {
    return;
  }
#endif
  // Tap-drop-to-start (T040): pressing the drop card with a selected,
  // unlocked hero starts the run. Checked before the hero loop.
  {
    float dropX = (DESIGN_WIDTH - DROP_CARD_W) / 2.0f;
    Rectangle dropRect = {dropX, HOME_DROP_Y, DROP_CARD_W, DROP_CARD_H};
    if (CheckCollisionPointRec(mousePos, dropRect)) {
      if (
        _selectedIndex >= 0 && _selectedIndex < static_cast<int>(_heroes.size()) &&
        !_heroes[_selectedIndex].locked
      ) {
        _screenManager->setSelectedHero(ScreenID::Game, _heroes[_selectedIndex]);
        _screenManager->switchTo(ScreenID::Game);
      }
      return;
    }
  }

  float heroGridY = HOME_GRID_Y;
  float startX = HOME_GRID_X;

  for (int i = 0; i < HERO_GRID_ROWS * HERO_GRID_COLS; ++i) {
    if (i >= static_cast<int>(_heroes.size())) {
      break;
    }

    if (_heroes[i].locked) {
      continue;
    }

    int col = i % HERO_GRID_COLS;
    int row = i / HERO_GRID_COLS;

    float cardX = startX + col * (HOME_HERO_CARD_W + HERO_GRID_GAP);
    float cardY = heroGridY + row * (HOME_HERO_CARD_H + HERO_GRID_GAP);

    Rectangle cardRect = {
      cardX - CLICK_PAD,
      cardY - CLICK_PAD,
      HOME_HERO_CARD_W + CLICK_PAD * 2,
      HOME_HERO_CARD_H + CLICK_PAD * 2
    };

    if (CheckCollisionPointRec(mousePos, cardRect)) {
      // Tap-select repair (T040): selecting on press makes a plain tap
      // (press + release without reaching the drop card) leave the hero
      // selected, so tap-drop-to-start works. Previously _selectedIndex
      // was only set by the unreachable handleClick select branch.
      _selectedIndex = i;
      _dragging = true;
      _dragSourceIndex = i;
      _dragOffset = {
        mousePos.x - (cardX + HOME_HERO_CARD_W / 2.0f),
        mousePos.y - (cardY + HOME_HERO_CARD_H / 2.0f)
      };
      _dragPosition = {mousePos.x - _dragOffset.x, mousePos.y - _dragOffset.y};
      _dropSlotHover = false;

      // Mirror to global drag state
      DragState& ds = getDragState();
      ds.active = true;
      ds.offset = _dragOffset;
      ds.position = _dragPosition;
      ds.sourceIndex = _dragSourceIndex;

      if (_res) {
        playSfx(*_res, Sfx::DealCard);
      }
      return;
    }
  }

  // Fallback: click-to-select for non-drag interaction
  handleClick(mousePos);
}

void HomeScreen::handleDragMove(Vector2 mousePos) {
  _dragPosition = {mousePos.x - _dragOffset.x, mousePos.y - _dragOffset.y};

  // Check if dragging over the drop slot
  float dropX = (DESIGN_WIDTH - DROP_CARD_W) / 2.0f;
  Rectangle dropRect = {dropX, HOME_DROP_Y, DROP_CARD_W, DROP_CARD_H};

  Vector2 heroCenter = {_dragPosition.x, _dragPosition.y};
  _dropSlotHover = CheckCollisionPointRec(heroCenter, dropRect);

  // Mirror to global drag state
  DragState& ds = getDragState();
  ds.position = _dragPosition;
}

void HomeScreen::handleDragEnd(Vector2 /*mousePos*/) {
  if (_dropSlotHover && _dragSourceIndex >= 0) {
    // Successful drop — start the game with this hero
    _selectedIndex = _dragSourceIndex;
    if (_res) {
      playSfx(*_res, Sfx::DealCard);
    }
    _screenManager->setSelectedHero(ScreenID::Game, _heroes[_dragSourceIndex]);
    _screenManager->switchTo(ScreenID::Game);
  }

  // Reset drag state
  _dragging = false;
  _dragSourceIndex = -1;
  _dropSlotHover = false;

  DragState& ds = getDragState();
  ds.active = false;
  ds.sourceIndex = -1;
}

} // namespace game
