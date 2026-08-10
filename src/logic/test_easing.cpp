// src/logic/test_easing.cpp — Unit tests for easing functions
#include "anim/easing.h"
#include "doctest/doctest.h"

using namespace game::anim;

TEST_CASE("lerp endpoints") {
  CHECK(lerp(0.f, 10.f, 0.f) == doctest::Approx(0.f));
  CHECK(lerp(0.f, 10.f, 1.f) == doctest::Approx(10.f));
  CHECK(lerp(0.f, 10.f, 0.5f) == doctest::Approx(5.f));
}

TEST_CASE("lerp reversed direction") {
  CHECK(lerp(10.f, 0.f, 0.f) == doctest::Approx(10.f));
  CHECK(lerp(10.f, 0.f, 1.f) == doctest::Approx(0.f));
  CHECK(lerp(10.f, 0.f, 0.5f) == doctest::Approx(5.f));
}

TEST_CASE("lerp negative values") {
  CHECK(lerp(-5.f, 5.f, 0.5f) == doctest::Approx(0.f));
  CHECK(lerp(-10.f, -5.f, 0.5f) == doctest::Approx(-7.5f));
}

TEST_CASE("easeInOut boundary") {
  CHECK(easeInOut(0.f) == doctest::Approx(0.f));
  CHECK(easeInOut(1.f) == doctest::Approx(1.f));
}

TEST_CASE("easeInOut midpoint") {
  CHECK(easeInOut(0.5f) == doctest::Approx(0.5f));
}

TEST_CASE("easeInOut symmetry") {
  // easeInOut should be symmetric around t=0.5
  CHECK(easeInOut(0.25f) == doctest::Approx(1.0f - easeInOut(0.75f)));
  CHECK(easeInOut(0.1f) == doctest::Approx(1.0f - easeInOut(0.9f)));
}

TEST_CASE("easeOut boundary") {
  CHECK(easeOut(0.f) == doctest::Approx(0.f));
  CHECK(easeOut(1.f) == doctest::Approx(1.f));
}

TEST_CASE("easeOut midpoint") {
  CHECK(easeOut(0.5f) == doctest::Approx(0.75f));
}

TEST_CASE("bounce returns 0 at t=0 and 1 at t=1") {
  CHECK(bounce(0.f) == doctest::Approx(0.f));
  CHECK(bounce(1.f) == doctest::Approx(1.f));
}

TEST_CASE("bounce midpoint positive") {
  CHECK(bounce(0.5f) > 0.f);
  CHECK(bounce(0.5f) < 1.f);
}

TEST_CASE("bounce non-monotonic") {
  // Bounce should have local maxima/minima (bouncing effect)
  float prev = bounce(0.f);
  bool hasDirectionChange = false;
  for (int i = 1; i <= 100; i++) {
    float t = i / 100.0f;
    float curr = bounce(t);
    if (curr < prev - 0.001f) {
      hasDirectionChange = true;
      break;
    }
    prev = curr;
  }
  CHECK(hasDirectionChange);
}
