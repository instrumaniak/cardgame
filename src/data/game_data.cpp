// src/data/game_data.cpp — JSON data loading and registry implementation
#include "data/game_data.h"

#include "core/paths.h"
#include "core/slugs.h"

#include <cctype>
#include <fstream>
#include <memory>
#include <nlohmann/json.hpp>
#include <sstream>

#ifdef PLATFORM_ANDROID
#include "raylib.h"
#endif

using json = nlohmann::json;

namespace game::data {

namespace {

CardType cardTypeFromString(const std::string& s) {
  if (s == "monster" || s == "monsters")
    return CardType::Monster;
  if (s == "shield" || s == "shields")
    return CardType::Shield;
  if (s == "heal" || s == "heals")
    return CardType::Heal;
  if (s == "gold" || s == "golds")
    return CardType::Gold;
  if (s == "item" || s == "items")
    return CardType::Item;
  if (s == "drop" || s == "drops")
    return CardType::Drop;
  if (s == "place" || s == "places")
    return CardType::Place;
  if (s == "biome" || s == "biomes")
    return CardType::Biome;
  if (s == "end")
    return CardType::EndCard;
  return CardType::Item;
}

std::string displayName(const std::string& slug) {
  std::string result;
  bool capitalizeNext = true;
  for (char c : slug) {
    if (c == '-' || c == '_') {
      result += ' ';
      capitalizeNext = true;
    } else if (capitalizeNext) {
      result += static_cast<char>(toupper(static_cast<unsigned char>(c)));
      capitalizeNext = false;
    } else {
      result += c;
    }
  }
  return result;
}

bool asciiDigit(char c) {
  return c >= '0' && c <= '9';
}

std::string replaceInteger(const std::string& text, int from, int to) {
  if (from == to) {
    return text;
  }

  const std::string fromText = std::to_string(from);
  const std::string toText = std::to_string(to);
  std::string result;
  result.reserve(text.size());

  size_t pos = 0;
  while (pos < text.size()) {
    bool match = text.compare(pos, fromText.size(), fromText) == 0;
    if (match) {
      bool leftBoundary = pos == 0 || !asciiDigit(text[pos - 1]);
      size_t end = pos + fromText.size();
      bool rightBoundary = end == text.size() || !asciiDigit(text[end]);
      if (leftBoundary && rightBoundary) {
        result += toText;
        pos = end;
        continue;
      }
    }
    result += text[pos];
    ++pos;
  }
  return result;
}

} // anonymous namespace

std::string readFile(const std::string& path) {
#ifdef PLATFORM_ANDROID
  // Shipped reads only. Non-asset relative paths would fall through raylib's
  // fopen wrapper to app-private/CWD and must never be readable here.
  // Accept both "assets/data/x.json" (pre-mapping) and "data/x.json"
  // (post-assetPath mapping); assetPath() produces the AAsset-relative form.
  if (
    path.empty() || path[0] == '/' || path[0] == '\\' ||
    (path.rfind(std::string(kAssetRoot) + "/", 0) != 0 && path.rfind("img/", 0) != 0 &&
     path.rfind("data/", 0) != 0 && path.rfind("audio/", 0) != 0 && path.rfind("fonts/", 0) != 0)
  ) {
    return "";
  }
  const std::string resolved = assetPath(path);
  if (resolved.empty()) {
    return "";
  }
  // Exception-safe form: copy before unload; UnloadFileText (never free()).
  std::unique_ptr<char, decltype(&UnloadFileText)> raw(
    LoadFileText(resolved.c_str()), &UnloadFileText
  );
  if (!raw) {
    return "";
  }
  return std::string(raw.get());
#else
  std::string resolved = path;
  if (path.rfind(std::string(kAssetRoot) + "/", 0) == 0) {
    resolved = assetPath(path);
    if (resolved.empty()) {
      return "";
    }
  }
  std::ifstream file(resolved);
  if (!file.is_open())
    return "";
  std::stringstream ss;
  ss << file.rdbuf();
  return ss.str();
#endif
}

void CardRegistry::loadFromJson(const std::string& jsonStr) {
  if (jsonStr.empty())
    return;
  try {
    json j = json::parse(jsonStr);

    auto parseEntry = [](const json& e) -> CardEntry {
      CardEntry entry;
      entry.slug = e.value("slug", "");
      entry.type = cardTypeFromString(e.value("type", ""));
      entry.value = e.value("value", 0);
      entry.name = e.value("name", "");
      entry.description = e.value("description", "");
      auto sp = e.value("sprite", json::object());
      entry.spriteX = sp.value("x", 0);
      entry.spriteY = sp.value("y", 0);
      entry.spriteW = sp.value("w", 0);
      entry.spriteH = sp.value("h", 0);
      return entry;
    };

    auto parseMonster = [](const json& e) -> MonsterEntry {
      MonsterEntry entry;
      entry.value = e.value("value", 0);
      entry.name = e.value("name", "");
      entry.description = e.value("description", "");
      auto sp = e.value("sprite", json::object());
      entry.spriteX = sp.value("x", 0);
      entry.spriteY = sp.value("y", 0);
      entry.spriteW = sp.value("w", 0);
      entry.spriteH = sp.value("h", 0);
      return entry;
    };

    for (auto& [typeStr, arr] : j.items()) {
      if (typeStr == "monsters") {
        for (auto& [biome, monsters] : arr.items()) {
          for (auto& e : monsters) {
            MonsterEntry entry = parseMonster(e);
            _monsters[biome][entry.value] = entry;
          }
        }
      } else if (typeStr == "shields" || typeStr == "heals" || typeStr == "golds") {
        CardType ct = cardTypeFromString(typeStr);
        for (auto& e : arr) {
          CardEntry entry = parseEntry(e);
          entry.type = ct;
          _byTypeValue[static_cast<int>(ct)][entry.value] = entry;
        }
      }
    }
  } catch (...) {
  }
}

Card CardRegistry::getCard(CardType type, int value) const {
  int typeInt = static_cast<int>(type);
  auto typeIt = _byTypeValue.find(typeInt);
  if (typeIt != _byTypeValue.end()) {
    auto valIt = typeIt->second.find(value);
    if (valIt != typeIt->second.end()) {
      const auto& e = valIt->second;
      return Card{
        e.slug, e.type, e.value, e.name, e.description, e.spriteX, e.spriteY, e.spriteW, e.spriteH
      };
    }
  }
  return Card{"", type, value, "", "", 0, 0, 0, 0};
}

Card CardRegistry::getMonster(const std::string& biome, int value) const {
  auto biomeIt = _monsters.find(biome);
  if (biomeIt != _monsters.end() && !biomeIt->second.empty()) {
    auto& byValue = biomeIt->second;
    auto valIt = byValue.find(value);
    const MonsterEntry* entry = nullptr;
    int sourceValue = value;
    if (valIt != byValue.end()) {
      entry = &valIt->second;
    } else {
      // Shipped level tables can out-pace per-biome art. Borrow only the
      // closest available sprite; name/description stay tied to this value.
      long long bestDistance = -1;
      for (const auto& kv : byValue) {
        long long distance = kv.first > value ? static_cast<long long>(kv.first) - value
                                              : static_cast<long long>(value) - kv.first;
        if (bestDistance < 0 || distance < bestDistance) {
          bestDistance = distance;
          sourceValue = kv.first;
          entry = &kv.second;
        }
      }
    }

    std::string name = entry->name;
    std::string description = entry->description;
    if (valIt == byValue.end()) {
      name = replaceInteger(name, sourceValue, value);
      description = replaceInteger(description, sourceValue, value);
    }

    return Card{
      "",
      CardType::Monster,
      value,
      name,
      description,
      entry->spriteX,
      entry->spriteY,
      entry->spriteW,
      entry->spriteH
    };
  }
  return Card{"", CardType::Monster, value, "", "", 0, 0, 0, 0};
}

bool CardRegistry::hasCard(CardType type, int value) const {
  int typeInt = static_cast<int>(type);
  auto typeIt = _byTypeValue.find(typeInt);
  if (typeIt == _byTypeValue.end())
    return false;
  return typeIt->second.find(value) != typeIt->second.end();
}

bool CardRegistry::hasMonster(const std::string& biome, int value) const {
  auto biomeIt = _monsters.find(biome);
  if (biomeIt == _monsters.end())
    return false;
  return biomeIt->second.find(value) != biomeIt->second.end();
}

void ItemRegistry::loadFromJson(const std::string& jsonStr) {
  if (jsonStr.empty())
    return;
  try {
    json j = json::parse(jsonStr);
    for (auto& e : j) {
      ItemEntry entry;
      entry.slug = e.value("slug", "");
      entry.name = e.value("name", "");
      entry.description = e.value("description", "");
      entry.allowMultiple = e.value("allow_multiple", true);
      auto sp = e.value("sprite", json::object());
      entry.spriteX = sp.value("x", 0);
      entry.spriteY = sp.value("y", 0);
      entry.spriteW = sp.value("w", 0);
      entry.spriteH = sp.value("h", 0);
      _bySlug[entry.slug] = entry;
    }
  } catch (...) {
  }
}

Card ItemRegistry::getItem(const std::string& slug) const {
  auto it = _bySlug.find(slug);
  if (it != _bySlug.end()) {
    const auto& e = it->second;
    return Card{
      e.slug, CardType::Item, 0, e.name, e.description, e.spriteX, e.spriteY, e.spriteW, e.spriteH
    };
  }
  return Card{slug, CardType::Item, 0, slug, "", 0, 0, 0, 0};
}

bool ItemRegistry::hasItem(const std::string& slug) const {
  return _bySlug.find(slug) != _bySlug.end();
}

void HeroRegistry::loadFromJson(const std::string& jsonStr) {
  if (jsonStr.empty())
    return;
  try {
    json j = json::parse(jsonStr);
    for (auto& e : j) {
      HeroData hero;
      hero.slug = e.value("slug", "");
      hero.name = e.value("name", "");
      hero.description = e.value("description", "");
      hero.lifeMax = e.value("life_max", 10);
      hero.shield = e.value("shield", 0);
      hero.cost = e.value("cost", 0);
      hero.locked = e.value("locked", true);
      hero.startingItems = e.value("starting_items", std::vector<std::string>{});
      auto sp = e.value("sprite", json::object());
      hero.spriteX = sp.value("x", 0);
      hero.spriteY = sp.value("y", 0);
      _bySlug[hero.slug] = hero;
    }
  } catch (...) {
  }
}

HeroData HeroRegistry::getHero(const std::string& slug) const {
  auto it = _bySlug.find(slug);
  if (it != _bySlug.end()) {
    return it->second;
  }
  HeroData hero;
  hero.slug = slug;
  hero.name = slug;
  hero.description = "";
  hero.lifeMax = 10;
  hero.shield = 0;
  hero.cost = 0;
  hero.locked = true;
  hero.spriteX = 0;
  hero.spriteY = 0;
  return hero;
}

std::vector<HeroData> HeroRegistry::allHeroes() const {
  std::vector<HeroData> result;
  result.reserve(_bySlug.size());
  for (auto& [slug, hero] : _bySlug) {
    result.push_back(hero);
  }
  return result;
}

bool HeroRegistry::hasHero(const std::string& slug) const {
  return _bySlug.find(slug) != _bySlug.end();
}

void LevelRegistry::loadFromJson(const std::string& jsonStr) {
  if (jsonStr.empty())
    return;
  try {
    json j = json::parse(jsonStr);
    for (auto& e : j) {
      LevelData level;
      level.rows = e.value("rows", 15);
      level.monsterRate = e.value("monster_rate", 100);
      level.shieldRate = e.value("shield_rate", 33);
      level.healRate = e.value("heal_rate", 33);
      level.goldRate = e.value("gold_rate", 33);
      level.itemRate = e.value("item_rate", 1);

      auto nbCards = e.value("nb_cards_by_row", json::object());
      for (auto& [k, v] : nbCards.items()) {
        level.nbCardsByRow[std::stoi(k)] = v.get<int>();
      }

      auto mVals = e.value("monster_values", json::object());
      for (auto& [k, v] : mVals.items()) {
        level.monsterValues[std::stoi(k)] = v.get<int>();
      }

      _levels.push_back(level);
    }
  } catch (...) {
  }
}

LevelData LevelRegistry::getLevel(int level) const {
  int idx = level - 1;
  if (idx >= 0 && idx < static_cast<int>(_levels.size())) {
    return _levels[idx];
  }
  LevelData def;
  def.rows = 15;
  def.monsterRate = 100;
  def.shieldRate = 33;
  def.healRate = 33;
  def.goldRate = 33;
  def.itemRate = 1;
  for (int i = 1; i <= 9; ++i) {
    def.nbCardsByRow[i] = (i == 3) ? 75 : (i == 2) ? 15 : 10;
    def.monsterValues[i] = 10;
  }
  return def;
}

void BiomeRegistry::loadFromJson(const std::string& jsonStr) {
  if (jsonStr.empty())
    return;
  try {
    json j = json::parse(jsonStr);
    for (auto& e : j) {
      BiomeData biome;
      biome.slug = e.value("slug", "");
      biome.name = e.value("name", "");
      biome.level = e.value("level", 1);
      _bySlug[biome.slug] = biome;
    }
  } catch (...) {
  }
}

BiomeData BiomeRegistry::getBiome(const std::string& slug) const {
  auto it = _bySlug.find(slug);
  if (it != _bySlug.end()) {
    return it->second;
  }
  BiomeData biome;
  biome.slug = slug;
  biome.name = slug;
  biome.level = 1;
  return biome;
}

std::vector<std::string> BiomeRegistry::getBiomesForLevel(int level) const {
  std::vector<std::string> result;
  for (auto& [slug, biome] : _bySlug) {
    if (biome.level == level) {
      result.push_back(slug);
    }
  }
  return result;
}

AllRegistries loadAllRegistries() {
  AllRegistries regs;
  regs.cards.loadFromJson(readFile(assetPath("assets/data/cards.json")));
  regs.items.loadFromJson(readFile(assetPath("assets/data/items.json")));
  regs.heroes.loadFromJson(readFile(assetPath("assets/data/heroes.json")));
  regs.levels.loadFromJson(readFile(assetPath("assets/data/levels.json")));
  regs.biomes.loadFromJson(readFile(assetPath("assets/data/biomes.json")));
  return regs;
}

void enrichBoard(
  std::vector<std::vector<CardSlot>>& board,
  const CardRegistry& cards,
  const ItemRegistry& items,
  const std::string& biome
) {
  for (auto& row : board) {
    for (auto& slot : row) {
      if (isEmptySlot(slot)) {
        continue;
      }

      Card& c = slot.card;
      switch (c.cardType) {
      case CardType::Monster: {
        // Generated monsters carry no biome slug, and bosses carry the "boss"
        // marker. Both resolve through the board's active biome.
        const std::string& lookup = (c.slug.empty() || c.slug == Cards::Boss) ? biome : c.slug;
        Card enriched = cards.getMonster(lookup, c.value);
        if (!enriched.name.empty()) {
          c.name = enriched.name;
          c.description = enriched.description;
          c.spriteX = enriched.spriteX;
          c.spriteY = enriched.spriteY;
          c.spriteW = enriched.spriteW;
          c.spriteH = enriched.spriteH;
        }
        break;
      }
      case CardType::Shield:
      case CardType::Heal:
      case CardType::Gold: {
        Card enriched = cards.getCard(c.cardType, c.value);
        if (!enriched.name.empty()) {
          c.slug = enriched.slug;
          c.name = enriched.name;
          c.description = enriched.description;
          c.spriteX = enriched.spriteX;
          c.spriteY = enriched.spriteY;
          c.spriteW = enriched.spriteW;
          c.spriteH = enriched.spriteH;
        }
        break;
      }
      case CardType::Item:
      case CardType::Drop: {
        if (c.name.empty() && !c.slug.empty()) {
          c.name = displayName(c.slug);
        }
        if (!c.slug.empty() && c.slug != std::string(Cards::Item)) {
          Card enriched = items.getItem(c.slug);
          if (!enriched.name.empty()) {
            c.name = enriched.name;
            c.description = enriched.description;
            c.spriteX = enriched.spriteX;
            c.spriteY = enriched.spriteY;
            c.spriteW = enriched.spriteW;
            c.spriteH = enriched.spriteH;
          }
        }
        break;
      }
      case CardType::Place:
      case CardType::Biome:
      case CardType::EndCard: {
        if (c.name.empty() && !c.slug.empty()) {
          c.name = displayName(c.slug);
        }
        break;
      }
      default:
        break;
      }
    }
  }
}

} // namespace game::data
