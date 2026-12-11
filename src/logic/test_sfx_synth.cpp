// src/logic/test_sfx_synth.cpp — Unit tests for the runtime SFX
// synthesizer (T046). Deterministic: no seeding beyond the fixed
// recipe table. Uses CHECK (house rule), never REQUIRE.
#include "doctest/doctest.h"
#include "logic/sfx_synth.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

using namespace game::logic;

namespace {

double dbfsOf(double linear) {
  return 20.0 * std::log10(linear);
}

double measuredRmsDbfs(const std::vector<std::int16_t>& pcm) {
  double sumSq = 0.0;
  for (std::int16_t v : pcm) {
    const double d = static_cast<double>(v) / 32768.0;
    sumSq += d * d;
  }
  return dbfsOf(std::sqrt(sumSq / static_cast<double>(pcm.size())));
}

double measuredPeakDbfs(const std::vector<std::int16_t>& pcm) {
  int peak = 0;
  for (std::int16_t v : pcm) {
    const int a = v < 0 ? -static_cast<int>(v) : static_cast<int>(v);
    if (a > peak) {
      peak = a;
    }
  }
  return dbfsOf(static_cast<double>(peak) / 32768.0);
}

} // namespace

TEST_CASE("sfx_synth — recipe table shape") {
  CHECK(synthInfos().size() == 8);
  CHECK(synthStems().size() == 8);
  for (size_t i = 0; i < synthInfos().size(); ++i) {
    CHECK(std::string(synthStems()[i]) == synthInfos()[i].stem);
    CHECK(synthInfos()[i].peakCeilingDbfs <= -1.0);
  }
  // Exact stem set (the playSfx keys): a typo or duplicate in the
  // recipe table would otherwise pass every render check while
  // leaving a real stem missing at runtime.
  const std::array<const char*, 8> expected = {
    "chest",
    "coins",
    "deal-card",
    "equip",
    "hit",
    "lose",
    "shield",
    "win",
  };
  std::set<std::string> actual;
  for (const char* stem : synthStems()) {
    actual.insert(stem);
  }
  CHECK(actual.size() == expected.size());
  for (const char* stem : expected) {
    CHECK(actual.count(stem) == 1);
  }
}

TEST_CASE("sfx_synth — per-stem render budgets") {
  for (const SynthInfo& info : synthInfos()) {
    INFO("stem: " << info.stem);
    const std::vector<std::int16_t> pcm = synthesizeSfx(info.stem);
    CHECK_FALSE(pcm.empty());

    const double expectedFrames = static_cast<double>(info.durationMs) * 44100.0 / 1000.0;
    const double toleranceFrames = 0.010 * 44100.0; // +-10 ms
    CHECK(std::abs(static_cast<double>(pcm.size()) - expectedFrames) <= toleranceFrames);

    // Not silence / garbage: a real render has most samples non-zero
    // and a sane crest factor under its peak ceiling.
    size_t nonZero = 0;
    for (std::int16_t v : pcm) {
      if (v != 0) {
        ++nonZero;
      }
    }
    CHECK(nonZero > pcm.size() / 2);
    // Click-free endpoints: attack ramps + the global fade-out land
    // exactly on zero at both ends of every render.
    CHECK(pcm.front() == 0);
    CHECK(pcm.back() == 0);
    CHECK(measuredPeakDbfs(pcm) <= info.peakCeilingDbfs);
    CHECK(std::abs(measuredRmsDbfs(pcm) - info.targetRmsDbfs) <= 0.5);
  }
}

TEST_CASE("sfx_synth — deterministic renders") {
  for (const char* stem : synthStems()) {
    INFO("stem: " << stem);
    const std::vector<std::int16_t> first = synthesizeSfx(stem);
    const std::vector<std::int16_t> second = synthesizeSfx(stem);
    CHECK(first == second);
  }
}

TEST_CASE("sfx_synth — deal-card is silent by 115 ms") {
  const std::vector<std::int16_t> pcm = synthesizeSfx("deal-card");
  CHECK_FALSE(pcm.empty());
  CHECK(pcm.size() * 1000 <= 150u * 44100u); // <= 150 ms, integer frames
  const size_t from115ms = static_cast<size_t>(0.115 * 44100.0);
  const double minus40Dbfs = 32768.0 * std::pow(10.0, -40.0 / 20.0); // ~327.7
  for (size_t i = from115ms; i < pcm.size(); ++i) {
    const double a = pcm[i] < 0 ? -static_cast<double>(pcm[i]) : static_cast<double>(pcm[i]);
    CHECK(a < minus40Dbfs);
  }
  // And it is a real swipe before that point (not an all-zero buffer).
  CHECK(measuredPeakDbfs(pcm) > -40.0);
}

TEST_CASE("sfx_synth — unknown stems render empty") {
  CHECK(synthesizeSfx("").empty());
  CHECK(synthesizeSfx("nope").empty());
  CHECK(synthesizeSfx("hit.mp3").empty());
  CHECK(synthesizeSfx("HIT").empty());
}
