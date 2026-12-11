// src/logic/sfx_synth.h — Pure runtime SFX synthesizer (T046)
// Renders the eight shipped sound effects as mono 44.1 kHz PCM16 from
// fixed recipes. Zero raylib includes (logic layer): ResourceManager is
// the only caller that touches raylib audio types. See docs/audio.md.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

namespace game::logic {

constexpr int kSynthSampleRate = 44100;

struct SynthInfo {
  const char* stem;
  int durationMs;
  float targetRmsDbfs;
  float peakCeilingDbfs;
};

// Fixed recipe table (stem, length, loudness budget per stem). Loudness
// targets preserve the legacy hierarchy: deal-card quiet/short, hit and
// shield loud, jingles (win/lose) below the impact sounds.
const std::array<SynthInfo, 8>& synthInfos();

// Stem-only view of the same table, for iteration in tests/dump code.
const std::array<const char*, 8>& synthStems();

// Renders one effect from its recipe. Returns mono 44.1 kHz PCM16
// (empty for an unknown stem). Deterministic: identical calls return
// byte-identical buffers (embedded sine table, integer phase
// accumulators, repeated-multiplication envelopes, fixed-seed RNG).
std::vector<std::int16_t> synthesizeSfx(std::string_view stem);

} // namespace game::logic
