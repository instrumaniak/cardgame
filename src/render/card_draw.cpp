// src/render/card_draw.cpp — Card face-up and face-down drawing functions
//
// T041: layer stack mirrors the web build's .card-front DOM order and CSS
// metrics (128x168 base, scaled by card width): cream bg + 5% right-half
// type tint, deco parchment, frame, clipped illustration (web transform),
// centred name below the icon, and the top-left value badge showing the
// modifier-adjusted value with an up/down arrow when items modify it.

#include "render/card_draw.h"

#include "core/colors.h"
#include "core/constants.h"
#include "core/res_keys.h"
#include "core/sprite_rects.h"
#include "core/sprite_transforms.h"
#include "core/typography.h"
#include "logic/items.h"
#include "raylib.h"

#include <algorithm>
#include <string>
#include <vector>

namespace game::render {

using namespace game;

namespace {

// Web base card size; all CSS pixel metrics below are in this space.
constexpr float WEB_CARD_W = 128.0f;

Color getTintColor(CardType type) {
  switch (type) {
  case CardType::Monster:
    return Colors::MonsterBg;
  case CardType::Heal:
    return Colors::HealBg;
  case CardType::Shield:
    return Colors::ShieldBg;
  case CardType::Gold:
    return Colors::GoldTint;
  default:
    return Colors::CardFront;
  }
}

Color getBgColor(CardType type) {
  switch (type) {
  case CardType::Item:
  case CardType::Drop:
    return Colors::MenuBg; // web .card.item/.drop bg #272620
  case CardType::Place:
    return Colors::PlaceBg; // web .card.place bg #f3d19f
  default:
    return Colors::CardFront; // web .card-front .bg cream #f4e3cb
  }
}

std::string_view getFrameKey(CardType type) {
  switch (type) {
  case CardType::Monster:
    return TexKeys::CardFramePurple;
  case CardType::Heal:
    return TexKeys::CardFrameRed;
  case CardType::Shield:
    return TexKeys::CardFrameGray;
  case CardType::Gold:
    return TexKeys::CardFrameYellow;
  case CardType::Item:
  case CardType::Drop:
  case CardType::Biome:
    return TexKeys::HeroFrame;
  case CardType::Place:
    return TexKeys::ChestFrame;
  case CardType::EndCard:
    return TexKeys::LightFrame;
  default:
    return TexKeys::HeroFrame;
  }
}

std::string_view getDecoKey(CardType type) {
  switch (type) {
  case CardType::Monster:
  case CardType::Heal:
  case CardType::Shield:
  case CardType::Gold:
    return TexKeys::CardBgDeco; // valued cards
  case CardType::Place:
    return TexKeys::CardBgDecoDark;
  default: // Item, Drop, Biome, EndCard: web *-no-value deco
    return TexKeys::CardBgDecoNoValue;
  }
}

bool hasValueBadge(CardType type) {
  // Web template: badge for every type except item/biome/place/drop/end.
  return type == CardType::Monster || type == CardType::Shield || type == CardType::Heal ||
         type == CardType::Gold;
}

bool hasName(CardType type) {
  // Web template: no name paragraph for monster/boss/end cards.
  return type != CardType::Monster && type != CardType::EndCard;
}

void drawFullRectTexture(
  const ResourceManager& res, std::string_view key, float x, float y, float w, float h, Color tint
) {
  if (!res.hasTex(std::string(key))) {
    return;
  }
  const Texture2D& tex = res.tex(std::string(key));
  Rectangle srcRect = {0, 0, static_cast<float>(tex.width), static_cast<float>(tex.height)};
  DrawTexturePro(tex, srcRect, {x, y, w, h}, {0, 0}, 0.0f, tint);
}

// Word-wrap `text` to lines no wider than maxWidth (measured with `style`).
std::vector<std::string>
wrapText(const ResourceManager& res, TextStyle style, const std::string& text, float maxWidth) {
  std::vector<std::string> lines;
  std::string current;
  size_t start = 0;
  while (start < text.size()) {
    size_t space = text.find(' ', start);
    std::string word =
      text.substr(start, space == std::string::npos ? std::string::npos : space - start);
    if (!word.empty()) {
      std::string candidate = current.empty() ? word : current + " " + word;
      Vector2 size = measureText(res, style, candidate.c_str());
      if (!current.empty() && size.x > maxWidth) {
        lines.push_back(current);
        current = word;
      } else {
        current = candidate;
      }
    }
    if (space == std::string::npos) {
      break;
    }
    start = space + 1;
  }
  if (!current.empty()) {
    lines.push_back(current);
  }
  return lines;
}

} // anonymous namespace

void drawCard(
  const ResourceManager& res,
  const Card& card,
  float x,
  float y,
  float w,
  float h,
  bool revealed,
  const std::vector<Card>& items,
  float opacity
) {
  if (!revealed) {
    drawCardBack(res, x, y, w, h);
    return;
  }

  const float sf = w / WEB_CARD_W; // web->card scale factor
  Color tint = WHITE;
  tint.a = static_cast<unsigned char>(opacity * 255.0f);

  // 1. Background: cream (or type override) inset 2px, rounded; valued types
  //    get the web bg:before 5% type tint on the right half.
  Rectangle bgRect = {x + 2.0f * sf, y + 2.0f * sf, w - 4.0f * sf, h - 4.0f * sf};
  DrawRectangleRounded(
    bgRect, CARD_ROUNDNESS, CARD_SEGMENTS, Fade(getBgColor(card.cardType), opacity)
  );
  if (hasValueBadge(card.cardType)) {
    Rectangle tintRect = {x + w / 2.0f, y + 2.0f * sf, w / 2.0f - 2.0f * sf, h - 4.0f * sf};
    DrawRectangleRec(tintRect, Fade(getTintColor(card.cardType), 0.05f * opacity));
  }

  // 2. Parchment deco overlay (full card, web background-size:100% 100%).
  drawFullRectTexture(res, getDecoKey(card.cardType), x, y, w, h, tint);

  // 3. Frame (web DOM draws it under the illustration; its centre is clear).
  drawFullRectTexture(res, getFrameKey(card.cardType), x, y, w, h, tint);

  // 4. Illustration: clipped to the inset-3px box, web transform applied.
  if (card.spriteW > 0 && card.spriteH > 0 && res.hasTex(std::string(TexKeys::Cards))) {
    const Texture2D& cardsTex = res.tex(std::string(TexKeys::Cards));
    IllustrationTransform tform = card.cardType == CardType::Monster
                                    ? monsterIllustrationTransform(card.visualSlug)
                                    : ILLUSTRATION_DEFAULT_ICON;
    // Web shifts item/drop/biome/end illustrations up 8px (margin-top:-8px).
    float marginTop = 0.0f;
    if (
      card.cardType == CardType::Item || card.cardType == CardType::Drop ||
      card.cardType == CardType::Biome || card.cardType == CardType::EndCard
    ) {
      marginTop = -8.0f * sf;
    }

    float clipX = x + 3.0f * sf;
    float clipY = y + 3.0f * sf;
    float clipW = w - 6.0f * sf;
    float clipH = h - 6.0f * sf;

    float dstW = static_cast<float>(card.spriteW) * tform.scale * sf;
    float dstH = static_cast<float>(card.spriteH) * tform.scale * sf;
    // CSS left/top:50% puts the box corner (not centre) at the container
    // centre, so the displayed centre offset is (0.5 + translate) of the
    // unscaled sprite size — the base translate(-50%,-50%) centres exactly.
    float centerX =
      clipX + clipW / 2.0f + (0.5f + tform.translateXPct) * static_cast<float>(card.spriteW) * sf;
    float centerY = clipY + clipH / 2.0f +
                    (0.5f + tform.translateYPct) * static_cast<float>(card.spriteH) * sf +
                    marginTop;
    Rectangle dstRect = {centerX - dstW / 2.0f, centerY - dstH / 2.0f, dstW, dstH};
    Rectangle srcRect = {
      static_cast<float>(card.spriteX),
      static_cast<float>(card.spriteY),
      tform.flipX ? -static_cast<float>(card.spriteW) : static_cast<float>(card.spriteW),
      static_cast<float>(card.spriteH)
    };

    BeginScissorMode(
      static_cast<int>(clipX),
      static_cast<int>(clipY),
      static_cast<int>(clipW),
      static_cast<int>(clipH)
    );
    DrawTexturePro(cardsTex, srcRect, dstRect, {0, 0}, 0.0f, tint);
    // Web biome/end illustrations get an inner biome-frame overlay.
    if (card.cardType == CardType::Biome || card.cardType == CardType::EndCard) {
      drawFullRectTexture(
        res, TexKeys::BiomeFrame, dstRect.x, dstRect.y, dstRect.width, dstRect.height, tint
      );
    }
    EndScissorMode();
  }

  // 5. Name: centred below the icon (web top: calc(50% + 32px)), PearSoda ink.
  if (hasName(card.cardType) && !card.name.empty()) {
    float maxWidth = w - 32.0f * sf; // web left/right 16px
    float nameY = y + h / 2.0f + 32.0f * sf;
    float lineHeight = 22.0f * sf + 2.0f;
    Color ink = (card.cardType == CardType::Item || card.cardType == CardType::Drop)
                  ? Fade(Colors::BodyGold, opacity)
                  : Fade(Colors::CardText, opacity);
    for (const std::string& line : wrapText(res, TextStyle::CardName, card.name, maxWidth)) {
      Vector2 size = measureText(res, TextStyle::CardName, line.c_str());
      float lineX = x + (w - size.x) / 2.0f;
      drawText(res, TextStyle::CardName, line.c_str(), lineX, nameY, ink);
      nameY += lineHeight;
    }
  }

  // 6. Value badge, top-left over the frame corner (web 8,8 34x32): the
  //    modifier-adjusted value, dark ink with the web's cream text outline,
  //    plus the cream-backed up/down modifier arrow at the badge's right.
  if (hasValueBadge(card.cardType)) {
    int modifier = 0;
    int displayValue = logic::getCardDisplayValue(card, items, modifier);
    float badgeX = x + 8.0f * sf;
    float badgeY = y + 8.0f * sf;
    float badgeW = 34.0f * sf;
    float badgeH = 32.0f * sf;

    const char* valueText = TextFormat("%d", displayValue);
    Vector2 valueSize = measureText(res, TextStyle::CardStat, valueText);
    drawTextOutlined(
      res,
      TextStyle::CardStat,
      valueText,
      badgeX + (badgeW - valueSize.x) / 2.0f,
      badgeY + (badgeH - valueSize.y) / 2.0f,
      Fade(Colors::CardText, opacity),
      Fade(Colors::CardFront, opacity),
      1.5f
    );

    if (modifier != 0 && res.hasTex(std::string(TexKeys::Icons))) {
      const Texture2D& iconsTex = res.tex(std::string(TexKeys::Icons));
      float arrowSize = 16.0f * sf;
      float arrowX = badgeX + badgeW + 1.0f * sf;
      // Web :after carries a 3px cream box-shadow backing.
      DrawRectangleRec(
        {arrowX - 3.0f * sf, badgeY - 3.0f * sf, arrowSize + 6.0f * sf, arrowSize + 6.0f * sf},
        Fade(Colors::CardFront, opacity)
      );
      Rectangle arrowSrc =
        modifier > 0 ? SpriteRects::Icons::ArrowUp : SpriteRects::Icons::ArrowDown;
      DrawTexturePro(
        iconsTex, arrowSrc, {arrowX, badgeY, arrowSize, arrowSize}, {0, 0}, 0.0f, tint
      );
    }
  }
}

void drawCardBack(const ResourceManager& res, float x, float y, float w, float h, float opacity) {
  const float sf = w / WEB_CARD_W;
  DrawRectangleRounded({x, y, w, h}, CARD_ROUNDNESS, CARD_SEGMENTS, Fade(Colors::MenuBg, opacity));

  // Web card-back.png centred at 64px on the 128px-wide card.
  if (res.hasTex(std::string(TexKeys::CardBack))) {
    const Texture2D& backTex = res.tex(std::string(TexKeys::CardBack));
    float backSize = 64.0f * sf;
    Rectangle srcRect = {
      0, 0, static_cast<float>(backTex.width), static_cast<float>(backTex.height)
    };
    Rectangle dstRect = {x + (w - backSize) / 2.0f, y + (h - backSize) / 2.0f, backSize, backSize};
    DrawTexturePro(backTex, srcRect, dstRect, {0, 0}, 0.0f, Fade(WHITE, opacity));
  }
}

void drawMonsterBubble(
  const ResourceManager& res, float x, float y, float w, float h, float animT
) {
  if (!res.hasTex(std::string(TexKeys::Bubble))) {
    return;
  }
  // Web keyframes bubble (0.75s): 0% scale 0/opacity 0, 20% scale 1.5,
  // 80% scale 1.25/opacity 1, 100% scale 1/opacity 0.
  float t = animT < 0.0f ? 0.0f : (animT > 1.0f ? 1.0f : animT);
  float scale = 1.0f;
  float opacity = 1.0f;
  if (t < 0.2f) {
    float k = t / 0.2f;
    scale = 1.5f * k;
    opacity = k;
  } else if (t < 0.8f) {
    scale = 1.5f - 0.25f * ((t - 0.2f) / 0.6f);
  } else {
    float k = (t - 0.8f) / 0.2f;
    scale = 1.25f - 0.25f * k;
    opacity = 1.0f - k;
  }
  const Texture2D& bubbleTex = res.tex(std::string(TexKeys::Bubble));
  const float sf = w / WEB_CARD_W;
  float bubbleSize = 32.0f * sf * scale;
  float centerX = x + w / 2.0f;
  float centerY = y + h * 0.15f;
  // bubble.png is the web 96x32 strip; the bubble glyph is frame 0.
  Rectangle srcRect = {0, 0, 32, 32};
  Rectangle dstRect = {
    centerX - bubbleSize / 2.0f, centerY - bubbleSize / 2.0f, bubbleSize, bubbleSize
  };
  DrawTexturePro(bubbleTex, srcRect, dstRect, {0, 0}, 0.0f, Fade(WHITE, opacity));
}

} // namespace game::render
