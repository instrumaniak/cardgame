// src/debug/trace_writer.h — JSONL event trace writer (T039 debug layer)
// Development-only: linked only when CARDGAME_DEBUG_TOOLS is ON. Pure logic
// never writes files; this layer serializes trace records built by logic.
#pragma once

#include "logic/trace.h"

#include <cstdint>
#include <fstream>
#include <string>

namespace game::debug {

class TraceWriter {
  std::ofstream _out;
  bool _open = false;
  std::string _path;

public:
  // Opens (truncating) the trace file, creating parent directories.
  // Returns false if the file cannot be opened; writing stays disabled.
  bool open(const std::string& path);
  bool isOpen() const {
    return _open;
  }
  const std::string& path() const {
    return _path;
  }
  void close();

  void writeRunStart(
    const std::string& heroSlug, int level, uint32_t seed, bool hasSeed, uint64_t boardFingerprint
  );
  void writeBoardGenerated(
    int level,
    const std::string& biome,
    bool inChest,
    const std::string& chestType,
    uint64_t boardFingerprint,
    int placedCount,
    int monsterCount
  );
  void writeCardPlayed(const logic::TurnTrace& trace);
  void writeCardResolved(
    const logic::TurnTrace& trace,
    const std::string& replacementCard,
    int replacementRow,
    int replacementCol
  );
  void writeWarning(const std::string& message);
  void writeRegenerated(uint32_t seed, uint64_t boardFingerprint);
  void writeDataReload(bool success, const std::vector<std::string>& messages);

private:
  void writeLine(const std::string& jsonLine);
};

} // namespace game::debug
