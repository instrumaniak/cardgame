// src/anim/anim.cpp — Bounce easing implementation

#include "anim/easing.h"

#include <algorithm>

namespace game::anim {

namespace {

float cubicBezierComponent(float u, float p1, float p2) {
  float v = 1.0f - u;
  return 3.0f * v * v * u * p1 + 3.0f * v * u * u * p2 + u * u * u;
}

} // namespace

float easeOutQuart(float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  if (t <= 0.0f || t >= 1.0f) {
    return t;
  }
  // Invert x(u) = t by bisection (x is monotonic for these control
  // points), then evaluate y(u). Control points: (0.165, 0.84),
  // (0.44, 1) — CSS cubic-bezier(0.165, 0.84, 0.44, 1).
  float lo = 0.0f;
  float hi = 1.0f;
  for (int i = 0; i < 40; ++i) {
    float mid = 0.5f * (lo + hi);
    if (cubicBezierComponent(mid, 0.165f, 0.44f) < t) {
      lo = mid;
    } else {
      hi = mid;
    }
  }
  return cubicBezierComponent(0.5f * (lo + hi), 0.84f, 1.0f);
}

// Bounce easing function (non-trivial, requires branching)
float bounce(float t) {
  if (t < 1.0f / 2.75f) {
    return 7.5625f * t * t;
  } else if (t < 2.0f / 2.75f) {
    t -= 1.5f / 2.75f;
    return 7.5625f * t * t + 0.75f;
  } else if (t < 2.5f / 2.75f) {
    t -= 2.25f / 2.75f;
    return 7.5625f * t * t + 0.9375f;
  } else {
    t -= 2.625f / 2.75f;
    return 7.5625f * t * t + 0.984375f;
  }
}

} // namespace game::anim
