// src/debug/sfx_dump.cpp — Debug-only WAV dump of synthesized SFX (T046)
#include "debug/sfx_dump.h"

#include "logic/sfx_synth.h"
#include "raylib.h"

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace game::debug {
namespace {

void writeU16Le(std::ofstream& out, std::uint16_t value) {
  const char bytes[2] = {static_cast<char>(value & 0xFFu), static_cast<char>((value >> 8) & 0xFFu)};
  out.write(bytes, 2);
}

void writeU32Le(std::ofstream& out, std::uint32_t value) {
  const char bytes[4] = {
    static_cast<char>(value & 0xFFu),
    static_cast<char>((value >> 8) & 0xFFu),
    static_cast<char>((value >> 16) & 0xFFu),
    static_cast<char>((value >> 24) & 0xFFu),
  };
  out.write(bytes, 4);
}

// Minimal 44-byte RIFF/fmt/data header, written byte-by-byte so the
// dump is little-endian on any host. No new dependencies.
bool writeWav(const std::string& path, const std::vector<std::int16_t>& pcm) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  if (!out.is_open()) {
    return false;
  }
  const std::uint32_t dataBytes = static_cast<std::uint32_t>(pcm.size() * 2);
  out.write("RIFF", 4);
  writeU32Le(out, 36u + dataBytes);
  out.write("WAVE", 4);
  out.write("fmt ", 4);
  writeU32Le(out, 16u); // fmt chunk size
  writeU16Le(out, 1u);  // PCM
  writeU16Le(out, 1u);  // mono
  writeU32Le(out, static_cast<std::uint32_t>(logic::kSynthSampleRate));
  writeU32Le(out, static_cast<std::uint32_t>(logic::kSynthSampleRate * 2)); // byte rate
  writeU16Le(out, 2u);                                                      // block align
  writeU16Le(out, 16u);                                                     // bits per sample
  out.write("data", 4);
  writeU32Le(out, dataBytes);
  for (std::int16_t sample : pcm) {
    writeU16Le(out, static_cast<std::uint16_t>(sample));
  }
  out.flush();
  return out.good();
}

} // namespace

bool dumpSynthWavsFromEnv() {
  const char* dirEnv = std::getenv("GAME_TEST_SFX_DUMP_DIR");
  if (dirEnv == nullptr || dirEnv[0] == '\0') {
    return false;
  }
  const std::string dir = dirEnv;
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  if (ec) {
    TraceLog(LOG_WARNING, "SFX_DUMP: cannot create dump dir [%s]", dir.c_str());
    return false;
  }

  // Time the synthesis itself (all 8 stems), not the file writes.
  const auto start = std::chrono::steady_clock::now();
  std::vector<std::vector<std::int16_t>> buffers;
  buffers.reserve(logic::synthStems().size());
  for (const char* stem : logic::synthStems()) {
    buffers.push_back(logic::synthesizeSfx(stem));
  }
  const auto stop = std::chrono::steady_clock::now();
  const double synthMs = std::chrono::duration<double, std::milli>(stop - start).count();

  bool allWritten = true;
  size_t written = 0;
  for (size_t i = 0; i < buffers.size(); ++i) {
    const std::string path =
      (std::filesystem::path(dir) / (std::string(logic::synthStems()[i]) + ".wav")).string();
    if (writeWav(path, buffers[i])) {
      ++written;
    } else {
      allWritten = false;
      TraceLog(LOG_WARNING, "SFX_DUMP: failed to write [%s]", path.c_str());
    }
  }
  TraceLog(
    LOG_INFO,
    "SFX_DUMP: wrote %zu/%zu wavs to [%s] (synth %.3f ms)",
    written,
    buffers.size(),
    dir.c_str(),
    synthMs
  );
  return allWritten;
}

} // namespace game::debug
