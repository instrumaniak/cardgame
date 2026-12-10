// src/logic/rng_utils.h — Portable bounded randomness on raw mt19937 output
// Pure game logic layer: no raylib includes, no I/O
#pragma once

#include <cstdint>
#include <random>
#include <string_view>
#include <vector>

namespace game::logic {

// std::mt19937 raw output is standardized by the C++ standard, but
// std::uniform_int_distribution and std::shuffle results are
// implementation-defined (libstdc++ != libc++). Every gameplay random choice
// therefore goes through boundedBelow() on raw engine output so a seed
// reproduces the same board and loot on desktop and Android.
// Version recorded in every sim run header and replay/scenario export.
inline constexpr int kRngStreamsVersion = 1;

// Uniform integer in [0, bound) with rejection sampling (no modulo bias).
// bound must be > 0 (bound == 0 defensively returns 0 without drawing);
// bound == 1 always returns 0 without drawing.
inline uint32_t boundedBelow(std::mt19937& rng, uint32_t bound) {
  if (bound <= 1) {
    return 0;
  }
  const uint32_t minValue = static_cast<uint32_t>(-bound) % bound;
  for (;;) {
    uint32_t value = rng();
    if (value >= minValue) {
      return value % bound;
    }
  }
}

// Uniform integer in [lo, hi] inclusive. hi must be >= lo. Span is computed
// in 64-bit so wide ranges cannot overflow signed int arithmetic.
inline int boundedRange(std::mt19937& rng, int lo, int hi) {
  if (hi <= lo) {
    return lo;
  }
  uint64_t span = static_cast<uint64_t>(static_cast<int64_t>(hi) - static_cast<int64_t>(lo)) + 1;
  if (span > 0xFFFFFFFFULL) {
    // Only possible for the full int range: one raw draw is the value.
    return static_cast<int>(static_cast<int64_t>(lo) + static_cast<int64_t>(rng()));
  }
  int64_t offset = static_cast<int64_t>(boundedBelow(rng, static_cast<uint32_t>(span)));
  return static_cast<int>(static_cast<int64_t>(lo) + offset);
}

// Fisher-Yates shuffle driven only by boundedBelow (portable replacement
// for implementation-defined std::shuffle).
template <typename T> void shufflePortable(std::vector<T>& items, std::mt19937& rng) {
  if (items.size() < 2) {
    return;
  }
  for (size_t i = items.size() - 1; i > 0; --i) {
    uint32_t j = boundedBelow(rng, static_cast<uint32_t>(i + 1));
    std::swap(items[i], items[j]);
  }
}

// Purpose-split stream seeds (BOARD/EFFECTS/BOT ...): FNV-1a over
// "version:seed:purpose" so streams are independent but reproducible.
// Legacy single-stream mode (one shared engine) remains available in the
// simulator for parity debugging against the in-game single _rng.
inline uint32_t deriveStreamSeed(uint32_t masterSeed, std::string_view purpose) {
  uint32_t hash = 2166136261u;
  auto mix = [&hash](char c) {
    hash ^= static_cast<unsigned char>(c);
    hash *= 16777619u;
  };
  for (char c : std::to_string(kRngStreamsVersion)) {
    mix(c);
  }
  mix(':');
  for (char c : std::to_string(masterSeed)) {
    mix(c);
  }
  mix(':');
  for (char c : purpose) {
    mix(c);
  }
  return hash;
}

inline std::mt19937 deriveStream(uint32_t masterSeed, std::string_view purpose) {
  return std::mt19937(deriveStreamSeed(masterSeed, purpose));
}

} // namespace game::logic
