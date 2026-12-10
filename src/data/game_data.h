// src/data/game_data.h — JSON data loading and registry types
// Data layer: no raylib includes
#pragma once

#include "core/entities.h"
#include "core/types.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace game::data {

struct CardEntry {
  std::string slug;
  CardType type;
  int value;
  std::string name;
  std::string description;
  int spriteX, spriteY, spriteW, spriteH;
};

struct MonsterEntry {
  int value;
  std::string name;
  std::string description;
  int spriteX, spriteY, spriteW, spriteH;
};

struct ItemEntry {
  std::string slug;
  std::string name;
  std::string description;
  // T039 ruling: JSON "type" is preserved (default "item"); type=drop items
  // (monster-egg) become CardType::Drop cards. playCard treats Item/Drop
  // identically for pickup, so this changes no production flow.
  std::string type;
  bool allowMultiple;
  int spriteX, spriteY, spriteW, spriteH;
};

struct HeroData {
  std::string slug;
  std::string name;
  std::string description;
  int lifeMax;
  int shield;
  int cost;
  bool locked;
  std::vector<std::string> startingItems;
  int spriteX, spriteY, spriteW, spriteH;
};

struct LevelData {
  int rows;
  int monsterRate, shieldRate, healRate, goldRate, itemRate;
  std::unordered_map<int, int> nbCardsByRow;
  // T039 ruling (supersedes the inconsistent legacy object): monster_values
  // is an ordered array multiset — uniform pick by index, boss = back().
  // Legacy objects are read as sorted keys with a warning.
  std::vector<int> monsterValues;
};

struct BiomeData {
  std::string slug;
  std::string name;
  int level;
};

// Strict-load diagnostics (T039): file/JSON-path messages, never thrown.
// Strict loaders build into temporaries and swap only on full success, so a
// malformed reload keeps the last-good registry untouched.
struct DataDiagnostics {
  std::vector<std::string> errors;
  std::vector<std::string> warnings;
  bool ok() const {
    return errors.empty();
  }
  void addError(const std::string& message) {
    errors.push_back(message);
  }
  void addWarning(const std::string& message) {
    warnings.push_back(message);
  }
  void merge(const DataDiagnostics& other) {
    errors.insert(errors.end(), other.errors.begin(), other.errors.end());
    warnings.insert(warnings.end(), other.warnings.begin(), other.warnings.end());
  }
};

class CardRegistry {
  // shields/heals/golds: type → (value → CardEntry)
  std::unordered_map<int, std::unordered_map<int, CardEntry>> _byTypeValue;
  // monsters: biome → (value → MonsterEntry)
  std::unordered_map<std::string, std::unordered_map<int, MonsterEntry>> _monsters;

public:
  void loadFromJson(const std::string& jsonStr);
  bool loadFromJsonStrict(
    const std::string& jsonStr, DataDiagnostics& diagnostics, const std::string& sourceName
  );
  Card getCard(CardType type, int value) const;
  Card getMonster(const std::string& biome, int value) const;
  bool hasCard(CardType type, int value) const;
  bool hasMonster(const std::string& biome, int value) const;
};

class ItemRegistry {
  std::unordered_map<std::string, ItemEntry> _bySlug;

public:
  void loadFromJson(const std::string& jsonStr);
  bool loadFromJsonStrict(
    const std::string& jsonStr, DataDiagnostics& diagnostics, const std::string& sourceName
  );
  Card getItem(const std::string& slug) const;
  bool hasItem(const std::string& slug) const;
  // Deterministic pseudo-random item slug for a generic board item card
  // (T043): sorted registry slugs indexed by hash. Empty registry -> "".
  std::string slugForHash(uint64_t hash) const;
  const ItemEntry* entry(const std::string& slug) const;
};

class HeroRegistry {
  std::unordered_map<std::string, HeroData> _bySlug;

public:
  void loadFromJson(const std::string& jsonStr);
  bool loadFromJsonStrict(
    const std::string& jsonStr, DataDiagnostics& diagnostics, const std::string& sourceName
  );
  HeroData getHero(const std::string& slug) const;
  std::vector<HeroData> allHeroes() const;
  bool hasHero(const std::string& slug) const;
};

class LevelRegistry {
  std::vector<LevelData> _levels;

public:
  void loadFromJson(const std::string& jsonStr);
  bool loadFromJsonStrict(
    const std::string& jsonStr, DataDiagnostics& diagnostics, const std::string& sourceName
  );
  LevelData getLevel(int level) const;
  size_t size() const {
    return _levels.size();
  }
  // Registry -> production LevelConfig (T039 wiring). Falls back to the
  // compiled defaults when the registry is empty or level out of range.
  LevelConfig toLevelConfig(int level) const;
};

class BiomeRegistry {
  std::unordered_map<std::string, BiomeData> _bySlug;

public:
  void loadFromJson(const std::string& jsonStr);
  bool loadFromJsonStrict(
    const std::string& jsonStr, DataDiagnostics& diagnostics, const std::string& sourceName
  );
  BiomeData getBiome(const std::string& slug) const;
  std::vector<std::string> getBiomesForLevel(int level) const;
};

struct AllRegistries {
  CardRegistry cards;
  ItemRegistry items;
  HeroRegistry heroes;
  LevelRegistry levels;
  BiomeRegistry biomes;
  DataDiagnostics diagnostics;
};

std::string readFile(const std::string& path);

AllRegistries loadAllRegistries();

// Strict whole-set reload (T039 hot reload path): loads into `out` and
// returns false without touching `out` if any file fails validation.
bool loadAllRegistriesStrict(AllRegistries& out, DataDiagnostics& diagnostics);

void enrichBoard(
  std::vector<std::vector<CardSlot>>& board,
  const CardRegistry& cards,
  const ItemRegistry& items,
  const std::string& biome
);

} // namespace game::data
