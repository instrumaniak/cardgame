// src/data/game_data.h — JSON data loading and registry types
// Data layer: no raylib includes
#pragma once

#include "core/entities.h"
#include "core/types.h"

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
  int spriteX, spriteY;
};

struct LevelData {
  int rows;
  int monsterRate, shieldRate, healRate, goldRate, itemRate;
  std::unordered_map<int, int> nbCardsByRow;
  std::unordered_map<int, int> monsterValues;
};

struct BiomeData {
  std::string slug;
  std::string name;
  int level;
};

class CardRegistry {
  // shields/heals/golds: type → (value → CardEntry)
  std::unordered_map<int, std::unordered_map<int, CardEntry>> _byTypeValue;
  // monsters: biome → (value → MonsterEntry)
  std::unordered_map<std::string, std::unordered_map<int, MonsterEntry>> _monsters;

public:
  void loadFromJson(const std::string& jsonStr);
  Card getCard(CardType type, int value) const;
  Card getMonster(const std::string& biome, int value) const;
  bool hasCard(CardType type, int value) const;
  bool hasMonster(const std::string& biome, int value) const;
};

class ItemRegistry {
  std::unordered_map<std::string, ItemEntry> _bySlug;

public:
  void loadFromJson(const std::string& jsonStr);
  Card getItem(const std::string& slug) const;
  bool hasItem(const std::string& slug) const;
};

class HeroRegistry {
  std::unordered_map<std::string, HeroData> _bySlug;

public:
  void loadFromJson(const std::string& jsonStr);
  HeroData getHero(const std::string& slug) const;
  std::vector<HeroData> allHeroes() const;
  bool hasHero(const std::string& slug) const;
};

class LevelRegistry {
  std::vector<LevelData> _levels;

public:
  void loadFromJson(const std::string& jsonStr);
  LevelData getLevel(int level) const;
};

class BiomeRegistry {
  std::unordered_map<std::string, BiomeData> _bySlug;

public:
  void loadFromJson(const std::string& jsonStr);
  BiomeData getBiome(const std::string& slug) const;
  std::vector<std::string> getBiomesForLevel(int level) const;
};

struct AllRegistries {
  CardRegistry cards;
  ItemRegistry items;
  HeroRegistry heroes;
  LevelRegistry levels;
  BiomeRegistry biomes;
};

std::string readFile(const std::string& path);

AllRegistries loadAllRegistries();

void enrichBoard(
  std::vector<std::vector<CardSlot>>& board,
  const CardRegistry& cards,
  const ItemRegistry& items,
  const std::string& biome
);

} // namespace game::data
