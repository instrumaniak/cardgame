// src/logic/test_input.cpp — Unit tests for input geometry helpers (T044)
#include "doctest/doctest.h"
#include "input/input.h"

using namespace game;

TEST_CASE("rectOverlapRatio disjoint rects") {
  Rectangle dragged = {0, 0, 100, 100};
  Rectangle right = {200, 0, 100, 100};
  Rectangle below = {0, 200, 100, 100};
  CHECK(rectOverlapRatio(dragged, right) == doctest::Approx(0.f));
  CHECK(rectOverlapRatio(dragged, below) == doctest::Approx(0.f));
  CHECK_FALSE(rectOverlapsEnough(dragged, right, 0.3f));
}

TEST_CASE("rectOverlapRatio containment and identity") {
  Rectangle dragged = {10, 10, 100, 100};
  Rectangle big = {0, 0, 148, 194};
  CHECK(rectOverlapRatio(dragged, dragged) == doctest::Approx(1.f));
  CHECK(rectOverlapRatio(dragged, big) == doctest::Approx(1.f));
}

TEST_CASE("rectOverlapRatio partial overlap (web .3 threshold)") {
  // Dragged 185x242 (board hero at 1.25x) over a 148x194 slot: sliding
  // it down from above the slot, the overlap ratio crosses 0.3 long
  // before the dragged centre enters the slot.
  Rectangle slot = {100, 300, 148, 194};
  // Centre still above the slot (centre y = 290 < 300), ~35% overlap.
  Rectangle dragged = {81, 169, 185, 242}; // centre (173.5, 290)
  CHECK(dragged.y + dragged.height / 2.0f < slot.y);
  CHECK(rectOverlapRatio(dragged, slot) >= doctest::Approx(0.3f).epsilon(0.15));
  CHECK(rectOverlapsEnough(dragged, slot, 0.3f));

  // Barely touching the slot corner: below threshold.
  Rectangle barely = {81, 40, 185, 242}; // bottom = 282 < 300? make overlap small instead
  barely.y = 90;                         // bottom 332, overlap height 32
  CHECK_FALSE(rectOverlapsEnough(barely, slot, 0.3f));
}

TEST_CASE("rectOverlapRatio degenerate dragged rect") {
  Rectangle empty = {0, 0, 0, 0};
  Rectangle target = {0, 0, 100, 100};
  CHECK(rectOverlapRatio(empty, target) == doctest::Approx(0.f));
}
