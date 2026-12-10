// src/anim/easing.h — Easing functions for animation tweening
#pragma once

#include "core/entities.h"

namespace game::anim {

// Linear interpolation between a and b by factor t (0..1)
constexpr float lerp(float a, float b, float t) {
  return a + (b - a) * t;
}

// Ease-in-out (quadratic): slow start and end, fast middle
constexpr float easeInOut(float t) {
  return t < 0.5f ? 2 * t * t : 1 - (-2 * t + 2) * (-2 * t + 2) / 2;
}

// Ease-out (quadratic): fast start, slow end
constexpr float easeOut(float t) {
  return 1 - (1 - t) * (1 - t);
}

// Bounce effect: defined in anim.cpp (non-trivial)
float bounce(float t);

// Web UI curve (T044): CSS cubic-bezier(0.165, 0.84, 0.44, 1) — the
// easeOutQuart used by every web transition/animation timing function.
// Defined in anim.cpp (requires solving the bezier's x(t) inversion).
float easeOutQuart(float t);

// Create a card flip effect (0.3s, scale Y 0→1)
inline VisualEffect createCardFlip(float x, float y) {
  VisualEffect effect;
  effect.type = EffectType::CardFlip;
  effect.x = x;
  effect.y = y;
  effect.value = 0.0f;
  effect.anim.start(0.3f);
  return effect;
}

// Create a damage flash effect (0.2s, red tint)
inline VisualEffect createDamageFlash(float x, float y) {
  VisualEffect effect;
  effect.type = EffectType::DamageFlash;
  effect.x = x;
  effect.y = y;
  effect.value = 0.0f;
  effect.anim.start(0.2f);
  return effect;
}

// Create a heal sparkle effect (0.5s, particles)
inline VisualEffect createHealSparkle(float x, float y) {
  VisualEffect effect;
  effect.type = EffectType::HealSparkle;
  effect.x = x;
  effect.y = y;
  effect.value = 0.0f;
  effect.anim.start(0.5f);
  return effect;
}

// Create a gold coin effect (0.4s, bounce scale)
inline VisualEffect createGoldCoin(float x, float y) {
  VisualEffect effect;
  effect.type = EffectType::GoldCoin;
  effect.x = x;
  effect.y = y;
  effect.value = 0.0f;
  effect.anim.start(0.4f);
  return effect;
}

// Create a fog fade effect (0.5s, alpha 0→255)
inline VisualEffect createFogFade(float x, float y) {
  VisualEffect effect;
  effect.type = EffectType::FogFade;
  effect.x = x;
  effect.y = y;
  effect.value = 0.0f;
  effect.anim.start(0.5f);
  return effect;
}

// Create a screen shake effect (0.3s, random offset)
inline VisualEffect createScreenShake() {
  VisualEffect effect;
  effect.type = EffectType::ScreenShake;
  effect.x = 0.0f;
  effect.y = 0.0f;
  effect.value = 0.0f;
  effect.anim.start(0.3f);
  return effect;
}

} // namespace game::anim
