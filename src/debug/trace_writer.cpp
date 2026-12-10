// src/debug/trace_writer.cpp — JSONL event trace writer implementation
#include "debug/trace_writer.h"

#include "logic/rng_utils.h"
#include "logic/scenario.h"

#include <filesystem>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace game::debug {

namespace {

std::string statusName(GameStatus status) {
  switch (status) {
  case GameStatus::NotStarted:
    return "not_started";
  case GameStatus::NotReady:
    return "not_ready";
  case GameStatus::Ready:
    return "ready";
  case GameStatus::HeroDrop:
    return "hero_drop";
  case GameStatus::MonsterAttack:
    return "monster_attack";
  case GameStatus::Win:
    return "win";
  case GameStatus::Lose:
    return "lose";
  }
  return "unknown";
}

// Lossy dump: corrupt registry strings with invalid UTF-8 must never throw
// out of the trace path (project no-exceptions rule).
std::string dumpSafe(const json& j) {
  return j.dump(-1, ' ', false, json::error_handler_t::replace);
}

json summaryJson(const logic::PlayerSummary& s) {
  json j;
  j["hp"] = s.hp;
  j["base_max_hp"] = s.baseMaxHp;
  j["effective_max_hp"] = s.effectiveMaxHp;
  j["shield"] = s.shield;
  j["gold"] = s.gold;
  j["level"] = s.currentLevel;
  j["row"] = s.currentRow;
  j["col"] = s.currentCol;
  j["status"] = statusName(s.status);
  j["athelas_used"] = s.athelasUsed;
  j["in_chest"] = s.inChest;
  j["hero"] = s.heroSlug;
  j["inventory"] = s.inventorySlugs;
  return j;
}

json cardJson(const Card& card) {
  json j;
  j["type"] = logic::cardTypeToScenarioString(card.cardType);
  j["slug"] = card.slug;
  j["value"] = card.value;
  j["name"] = card.name;
  j["sprite"] = {
    {"x", card.spriteX}, {"y", card.spriteY}, {"w", card.spriteW}, {"h", card.spriteH}
  };
  return j;
}

json effectJson(const CardEffect& e) {
  json j;
  j["damage"] = e.damage;
  j["hp_damage"] = e.hpDamage;
  j["shield_absorbed"] = e.shieldAbsorbed;
  j["shield_remaining"] = e.shieldRemaining;
  j["healed"] = e.healed;
  j["gold_earned"] = e.goldEarned;
  j["shield_gained"] = e.shieldGained;
  j["dodged"] = e.dodged;
  j["monster_attacked"] = e.monsterAttacked;
  j["message"] = e.message;
  j["sound"] = static_cast<int>(e.soundEffect);
  return j;
}

} // anonymous namespace

bool TraceWriter::open(const std::string& path) {
  close();
  std::error_code ec;
  std::filesystem::path filePath(path);
  if (filePath.has_parent_path()) {
    std::filesystem::create_directories(filePath.parent_path(), ec);
    if (ec) {
      _path = path;
      return false;
    }
  }
  _out.open(path, std::ios::out | std::ios::trunc);
  _open = _out.is_open() && _out.good();
  _path = path;
  return _open;
}

void TraceWriter::close() {
  if (_out.is_open()) {
    _out.close();
  }
  _open = false;
}

void TraceWriter::writeLine(const std::string& jsonLine) {
  if (!_open) {
    return;
  }
  _out << jsonLine << "\n";
  _out.flush();
}

void TraceWriter::writeRunStart(
  const std::string& heroSlug, int level, uint32_t seed, bool hasSeed, uint64_t boardFingerprint
) {
  json j;
  j["event"] = "run_start";
  j["hero"] = heroSlug;
  j["level"] = level;
  if (hasSeed) {
    j["seed"] = seed;
  }
  j["rng_streams_version"] = logic::kRngStreamsVersion;
  j["board_fingerprint"] = boardFingerprint;
  writeLine(dumpSafe(j));
}

void TraceWriter::writeBoardGenerated(
  int level,
  const std::string& biome,
  bool inChest,
  const std::string& chestType,
  uint64_t boardFingerprint,
  int placedCount,
  int monsterCount
) {
  json j;
  j["event"] = "board_generated";
  j["level"] = level;
  j["biome"] = biome;
  j["in_chest"] = inChest;
  j["chest_type"] = chestType;
  j["board_fingerprint"] = boardFingerprint;
  j["placed_count"] = placedCount;
  j["monster_count"] = monsterCount;
  writeLine(dumpSafe(j));
}

void TraceWriter::writeCardPlayed(const logic::TurnTrace& trace) {
  json j;
  j["event"] = "card_played";
  j["row"] = trace.row;
  j["col"] = trace.col;
  j["card"] = cardJson(trace.card);
  j["before"] = summaryJson(trace.before);
  writeLine(dumpSafe(j));
}

void TraceWriter::writeCardResolved(
  const logic::TurnTrace& trace,
  const std::string& replacementCard,
  int replacementRow,
  int replacementCol
) {
  json j;
  j["event"] = "card_resolved";
  j["row"] = trace.row;
  j["col"] = trace.col;
  j["effect"] = effectJson(trace.effect);
  j["before"] = summaryJson(trace.before);
  j["after"] = summaryJson(trace.after);
  j["item_added"] = trace.inventoryDiff.added;
  j["item_removed"] = trace.inventoryDiff.removed;
  if (trace.effect.monsterAttacked) {
    j["monster_passive_attack"] = true;
    if (replacementRow >= 0) {
      j["replacement_loot"] = replacementCard;
      j["replacement_row"] = replacementRow;
      j["replacement_col"] = replacementCol;
    }
  }
  j["board_fingerprint_after"] = trace.boardFingerprintAfter;
  writeLine(dumpSafe(j));
}

void TraceWriter::writeWarning(const std::string& message) {
  json j;
  j["event"] = "warning";
  j["message"] = message;
  writeLine(dumpSafe(j));
}

void TraceWriter::writeRegenerated(uint32_t seed, uint64_t boardFingerprintValue) {
  json j;
  j["event"] = "board_regenerated";
  j["seed"] = seed;
  j["board_fingerprint"] = boardFingerprintValue;
  writeLine(dumpSafe(j));
}

void TraceWriter::writeDataReload(bool success, const std::vector<std::string>& messages) {
  json j;
  j["event"] = success ? "data_reloaded" : "data_reload_failed";
  j["messages"] = messages;
  j["policy"] = "re-enrich only; last-good kept on failure";
  writeLine(dumpSafe(j));
}

} // namespace game::debug
