// src/data/game_data.cpp — JSON data loading and registry implementation
#include "data/game_data.h"

#include "core/paths.h"
#include "core/slugs.h"
#include "core/sprite_rects.h"

#include <algorithm>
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

// --- Strict loader helpers (T039): no-throw parse, JSON-path diagnostics ---

std::string diagAt(const std::string& source, const std::string& where, const std::string& msg) {
  return source + ": " + where + " " + msg;
}

bool parseJsonStrict(
  const std::string& jsonStr, const std::string& source, DataDiagnostics& diagnostics, json& out
) {
  if (jsonStr.empty()) {
    diagnostics.addError(diagAt(source, "$", "empty input"));
    return false;
  }
  out = json::parse(jsonStr, nullptr, false);
  if (out.is_discarded()) {
    diagnostics.addError(diagAt(source, "$", "malformed JSON"));
    return false;
  }
  return true;
}

bool strictString(
  const json& obj,
  const char* key,
  std::string& out,
  DataDiagnostics& diagnostics,
  const std::string& source,
  const std::string& where,
  bool required
) {
  if (!obj.contains(key)) {
    if (required) {
      diagnostics.addError(diagAt(source, where + "." + key, "missing required string"));
      return false;
    }
    return true;
  }
  if (!obj[key].is_string()) {
    diagnostics.addError(diagAt(source, where + "." + key, "expected string"));
    return false;
  }
  out = obj[key].get<std::string>();
  return true;
}

bool strictInt(
  const json& obj,
  const char* key,
  long long& out,
  DataDiagnostics& diagnostics,
  const std::string& source,
  const std::string& where,
  bool required
) {
  if (!obj.contains(key)) {
    if (required) {
      diagnostics.addError(diagAt(source, where + "." + key, "missing required integer"));
      return false;
    }
    return true;
  }
  if (!obj[key].is_number_integer()) {
    diagnostics.addError(diagAt(source, where + "." + key, "expected integer"));
    return false;
  }
  out = obj[key].get<long long>();
  return true;
}

bool intInRange(long long v, long long lo, long long hi);

bool strictSprite(
  const json& entry,
  int& x,
  int& y,
  int& w,
  int& h,
  DataDiagnostics& diagnostics,
  const std::string& source,
  const std::string& where,
  bool requireSize
) {
  if (!entry.contains("sprite") || !entry["sprite"].is_object()) {
    diagnostics.addError(diagAt(source, where + ".sprite", "expected sprite object"));
    return false;
  }
  const auto& sp = entry["sprite"];
  long long xv = 0;
  long long yv = 0;
  long long wv = 0;
  long long hv = 0;
  bool ok = strictInt(sp, "x", xv, diagnostics, source, where + ".sprite", true);
  ok &= strictInt(sp, "y", yv, diagnostics, source, where + ".sprite", true);
  if (requireSize) {
    ok &= strictInt(sp, "w", wv, diagnostics, source, where + ".sprite", true);
    ok &= strictInt(sp, "h", hv, diagnostics, source, where + ".sprite", true);
    if (wv <= 0 || hv <= 0) {
      diagnostics.addError(diagAt(source, where + ".sprite", "w/h must be > 0"));
      ok = false;
    }
  }
  if (xv < 0 || yv < 0) {
    diagnostics.addError(diagAt(source, where + ".sprite", "x/y must be >= 0"));
    ok = false;
  }
  // Range-check before narrowing to int (atlas-bounds enforcement itself is
  // the offline check-assets gate; here we guarantee no overflow/UB).
  if (xv > 10000000 || yv > 10000000 || wv > 10000000 || hv > 10000000) {
    diagnostics.addError(diagAt(source, where + ".sprite", "coordinate out of range"));
    ok = false;
  }
  x = intInRange(xv, 0, 10000000) ? static_cast<int>(xv) : 0;
  y = intInRange(yv, 0, 10000000) ? static_cast<int>(yv) : 0;
  w = intInRange(wv, 0, 10000000) ? static_cast<int>(wv) : 0;
  h = intInRange(hv, 0, 10000000) ? static_cast<int>(hv) : 0;
  return ok;
}

bool intInRange(long long v, long long lo, long long hi) {
  return v >= lo && v <= hi;
}

// Decimal keys only ("1abc", "+1", " 1" rejected); full consumption required.
bool parseStrictKey(const std::string& key, long long& out) {
  if (key.empty()) {
    return false;
  }
  for (char c : key) {
    if (c < '0' || c > '9') {
      return false;
    }
  }
  try {
    size_t pos = 0;
    out = std::stoll(key, &pos);
    return pos == key.size();
  } catch (...) {
    return false;
  }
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
  DataDiagnostics diagnostics;
  loadFromJsonStrict(jsonStr, diagnostics, "<legacy loadFromJson>");
}

bool CardRegistry::loadFromJsonStrict(
  const std::string& jsonStr, DataDiagnostics& diagnostics, const std::string& sourceName
) {
  json j;
  if (!parseJsonStrict(jsonStr, sourceName, diagnostics, j)) {
    return false;
  }
  if (!j.is_object()) {
    diagnostics.addError(diagAt(sourceName, "$", "expected object"));
    return false;
  }

  for (const char* section : {"monsters", "shields", "heals", "golds"}) {
    if (!j.contains(section)) {
      diagnostics.addError(
        diagAt(sourceName, "$." + std::string(section), "missing required section")
      );
      return false;
    }
  }

  std::unordered_map<int, std::unordered_map<int, CardEntry>> byTypeValue;
  std::unordered_map<std::string, std::unordered_map<int, MonsterEntry>> monsters;
  bool ok = true;

  for (auto& [typeStr, arr] : j.items()) {
    std::string section = "$." + typeStr;
    if (typeStr == "monsters") {
      if (!arr.is_object()) {
        diagnostics.addError(diagAt(sourceName, section, "expected biome object"));
        ok = false;
        continue;
      }
      if (arr.empty()) {
        diagnostics.addError(diagAt(sourceName, section, "expected non-empty biome object"));
        ok = false;
        continue;
      }
      for (auto& [biome, biomeArr] : arr.items()) {
        if (!biomeArr.is_array() || biomeArr.empty()) {
          diagnostics.addError(diagAt(sourceName, section + "." + biome, "expected array"));
          ok = false;
          continue;
        }
        size_t i = 0;
        for (auto& e : biomeArr) {
          std::string where = section + "." + biome + "[" + std::to_string(i++) + "]";
          MonsterEntry entry{};
          long long value = 0;
          bool entryOk = e.is_object();
          if (!entryOk) {
            diagnostics.addError(diagAt(sourceName, where, "expected object"));
            ok = false;
            continue;
          }
          entryOk &= strictInt(e, "value", value, diagnostics, sourceName, where, true);
          entryOk &= strictString(e, "name", entry.name, diagnostics, sourceName, where, true);
          entryOk &= strictString(
            e, "description", entry.description, diagnostics, sourceName, where, false
          );
          entryOk &= strictSprite(
            e,
            entry.spriteX,
            entry.spriteY,
            entry.spriteW,
            entry.spriteH,
            diagnostics,
            sourceName,
            where,
            true
          );
          if (!intInRange(value, 0, 100000)) {
            diagnostics.addError(diagAt(sourceName, where + ".value", "out of range [0,100000]"));
            entryOk = false;
          }
          if (!entryOk) {
            ok = false;
            continue;
          }
          entry.value = static_cast<int>(value);
          if (entry.name.empty()) {
            diagnostics.addError(diagAt(sourceName, where + ".name", "must not be empty"));
            ok = false;
            continue;
          }
          if (monsters[biome].count(entry.value) != 0) {
            diagnostics.addError(diagAt(sourceName, where, "duplicate monster (biome,value)"));
            ok = false;
            continue;
          }
          monsters[biome][entry.value] = entry;
        }
      }
    } else if (typeStr == "shields" || typeStr == "heals" || typeStr == "golds") {
      if (!arr.is_array()) {
        diagnostics.addError(diagAt(sourceName, section, "expected array"));
        ok = false;
        continue;
      }
      if (arr.empty()) {
        diagnostics.addError(diagAt(sourceName, section, "expected non-empty array"));
        ok = false;
        continue;
      }
      CardType ct = cardTypeFromString(typeStr);
      size_t i = 0;
      for (auto& e : arr) {
        std::string where = section + "[" + std::to_string(i++) + "]";
        CardEntry entry{};
        long long value = 0;
        if (!e.is_object()) {
          diagnostics.addError(diagAt(sourceName, where, "expected object"));
          ok = false;
          continue;
        }
        bool entryOk = true;
        entryOk &= strictString(e, "slug", entry.slug, diagnostics, sourceName, where, true);
        entryOk &= strictInt(e, "value", value, diagnostics, sourceName, where, true);
        entryOk &= strictString(e, "name", entry.name, diagnostics, sourceName, where, true);
        entryOk &=
          strictString(e, "description", entry.description, diagnostics, sourceName, where, false);
        std::string typeText;
        entryOk &= strictString(e, "type", typeText, diagnostics, sourceName, where, false);
        if (!typeText.empty() && cardTypeFromString(typeText) != ct) {
          diagnostics.addError(diagAt(sourceName, where + ".type", "type disagrees with section"));
          entryOk = false;
        }
        entryOk &= strictSprite(
          e,
          entry.spriteX,
          entry.spriteY,
          entry.spriteW,
          entry.spriteH,
          diagnostics,
          sourceName,
          where,
          true
        );
        if (!intInRange(value, 0, 100000)) {
          diagnostics.addError(diagAt(sourceName, where + ".value", "out of range [0,100000]"));
          entryOk = false;
        }
        if (!entryOk) {
          ok = false;
          continue;
        }
        entry.type = ct;
        entry.value = static_cast<int>(value);
        if (entry.slug.empty() || entry.name.empty()) {
          diagnostics.addError(diagAt(sourceName, where, "slug/name must not be empty"));
          ok = false;
          continue;
        }
        if (byTypeValue[static_cast<int>(ct)].count(entry.value) != 0) {
          diagnostics.addError(diagAt(sourceName, where, "duplicate (type,value) entry"));
          ok = false;
          continue;
        }
        byTypeValue[static_cast<int>(ct)][entry.value] = entry;
      }
    } else {
      diagnostics.addWarning(diagAt(sourceName, section, "unknown section ignored"));
    }
  }

  if (!ok) {
    return false; // last-good registry untouched
  }
  _byTypeValue = std::move(byTypeValue);
  _monsters = std::move(monsters);
  return true;
}

Card CardRegistry::getCard(CardType type, int value) const {
  int typeInt = static_cast<int>(type);
  auto typeIt = _byTypeValue.find(typeInt);
  if (typeIt != _byTypeValue.end()) {
    auto valIt = typeIt->second.find(value);
    if (valIt != typeIt->second.end()) {
      const auto& e = valIt->second;
      return Card{
        e.slug,
        e.type,
        e.value,
        e.name,
        e.description,
        e.spriteX,
        e.spriteY,
        e.spriteW,
        e.spriteH,
        e.slug
      };
    }
  }
  return Card{"", type, value, "", "", 0, 0, 0, 0, ""};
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
      entry->spriteH,
      biome + "-" + std::to_string(sourceValue)
    };
  }
  return Card{"", CardType::Monster, value, "", "", 0, 0, 0, 0, ""};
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
  DataDiagnostics diagnostics;
  loadFromJsonStrict(jsonStr, diagnostics, "<legacy loadFromJson>");
}

bool ItemRegistry::loadFromJsonStrict(
  const std::string& jsonStr, DataDiagnostics& diagnostics, const std::string& sourceName
) {
  json j;
  if (!parseJsonStrict(jsonStr, sourceName, diagnostics, j)) {
    return false;
  }
  if (!j.is_array()) {
    diagnostics.addError(diagAt(sourceName, "$", "expected array"));
    return false;
  }
  if (j.empty()) {
    diagnostics.addError(diagAt(sourceName, "$", "expected non-empty array"));
    return false;
  }
  std::unordered_map<std::string, ItemEntry> bySlug;
  bool ok = true;
  size_t i = 0;
  for (auto& e : j) {
    std::string where = "$[" + std::to_string(i++) + "]";
    if (!e.is_object()) {
      diagnostics.addError(diagAt(sourceName, where, "expected object"));
      ok = false;
      continue;
    }
    ItemEntry entry{};
    entry.type = "item";
    entry.allowMultiple = true;
    bool entryOk = true;
    entryOk &= strictString(e, "slug", entry.slug, diagnostics, sourceName, where, true);
    entryOk &= strictString(e, "name", entry.name, diagnostics, sourceName, where, true);
    entryOk &=
      strictString(e, "description", entry.description, diagnostics, sourceName, where, false);
    entryOk &= strictString(e, "type", entry.type, diagnostics, sourceName, where, false);
    if (entry.type != "item" && entry.type != "drop") {
      diagnostics.addError(diagAt(sourceName, where + ".type", "must be 'item' or 'drop'"));
      entryOk = false;
    }
    if (e.contains("allow_multiple")) {
      if (!e["allow_multiple"].is_boolean()) {
        diagnostics.addError(diagAt(sourceName, where + ".allow_multiple", "expected boolean"));
        entryOk = false;
      } else {
        entry.allowMultiple = e["allow_multiple"].get<bool>();
      }
    }
    entryOk &= strictSprite(
      e,
      entry.spriteX,
      entry.spriteY,
      entry.spriteW,
      entry.spriteH,
      diagnostics,
      sourceName,
      where,
      true
    );
    if (entry.slug.empty()) {
      diagnostics.addError(diagAt(sourceName, where + ".slug", "must not be empty"));
      entryOk = false;
    }
    if (entry.name.empty()) {
      diagnostics.addError(diagAt(sourceName, where + ".name", "must not be empty"));
      entryOk = false;
    }
    if (!entryOk) {
      ok = false;
      continue;
    }
    if (bySlug.count(entry.slug) != 0) {
      diagnostics.addError(diagAt(sourceName, where + ".slug", "duplicate item slug"));
      ok = false;
      continue;
    }
    bySlug[entry.slug] = entry;
  }
  if (!ok) {
    return false;
  }
  _bySlug = std::move(bySlug);
  return true;
}

Card ItemRegistry::getItem(const std::string& slug) const {
  auto it = _bySlug.find(slug);
  if (it != _bySlug.end()) {
    const auto& e = it->second;
    CardType type = (e.type == "drop") ? CardType::Drop : CardType::Item;
    return Card{
      e.slug, type, 0, e.name, e.description, e.spriteX, e.spriteY, e.spriteW, e.spriteH, e.slug
    };
  }
  return Card{slug, CardType::Item, 0, slug, "", 0, 0, 0, 0, ""};
}

std::string ItemRegistry::slugForHash(uint64_t hash) const {
  if (_bySlug.empty()) {
    return "";
  }
  std::vector<std::string> slugs;
  slugs.reserve(_bySlug.size());
  for (const auto& [slug, entry] : _bySlug) {
    slugs.push_back(slug);
  }
  std::sort(slugs.begin(), slugs.end());
  return slugs[static_cast<size_t>(hash % slugs.size())];
}

bool ItemRegistry::hasItem(const std::string& slug) const {
  return _bySlug.find(slug) != _bySlug.end();
}

const ItemEntry* ItemRegistry::entry(const std::string& slug) const {
  auto it = _bySlug.find(slug);
  return it == _bySlug.end() ? nullptr : &it->second;
}

void HeroRegistry::loadFromJson(const std::string& jsonStr) {
  DataDiagnostics diagnostics;
  loadFromJsonStrict(jsonStr, diagnostics, "<legacy loadFromJson>");
}

bool HeroRegistry::loadFromJsonStrict(
  const std::string& jsonStr, DataDiagnostics& diagnostics, const std::string& sourceName
) {
  json j;
  if (!parseJsonStrict(jsonStr, sourceName, diagnostics, j)) {
    return false;
  }
  if (!j.is_array()) {
    diagnostics.addError(diagAt(sourceName, "$", "expected array"));
    return false;
  }
  if (j.empty()) {
    diagnostics.addError(diagAt(sourceName, "$", "expected non-empty array"));
    return false;
  }
  std::unordered_map<std::string, HeroData> bySlug;
  bool ok = true;
  size_t i = 0;
  for (auto& e : j) {
    std::string where = "$[" + std::to_string(i++) + "]";
    if (!e.is_object()) {
      diagnostics.addError(diagAt(sourceName, where, "expected object"));
      ok = false;
      continue;
    }
    HeroData hero{};
    long long lifeMax = 10;
    long long shield = 0;
    long long cost = 0;
    bool entryOk = true;
    entryOk &= strictString(e, "slug", hero.slug, diagnostics, sourceName, where, true);
    entryOk &= strictString(e, "name", hero.name, diagnostics, sourceName, where, true);
    entryOk &=
      strictString(e, "description", hero.description, diagnostics, sourceName, where, false);
    entryOk &= strictInt(e, "life_max", lifeMax, diagnostics, sourceName, where, true);
    entryOk &= strictInt(e, "shield", shield, diagnostics, sourceName, where, false);
    entryOk &= strictInt(e, "cost", cost, diagnostics, sourceName, where, false);
    hero.locked = true;
    if (e.contains("locked")) {
      if (!e["locked"].is_boolean()) {
        diagnostics.addError(diagAt(sourceName, where + ".locked", "expected boolean"));
        entryOk = false;
      } else {
        hero.locked = e["locked"].get<bool>();
      }
    }
    if (e.contains("starting_items")) {
      if (!e["starting_items"].is_array()) {
        diagnostics.addError(
          diagAt(sourceName, where + ".starting_items", "expected string array")
        );
        entryOk = false;
      } else {
        for (const auto& item : e["starting_items"]) {
          if (!item.is_string()) {
            diagnostics.addError(
              diagAt(sourceName, where + ".starting_items", "entries must be strings")
            );
            entryOk = false;
            break;
          }
          hero.startingItems.push_back(item.get<std::string>());
        }
      }
    }
    entryOk &= strictSprite(
      e,
      hero.spriteX,
      hero.spriteY,
      hero.spriteW,
      hero.spriteH,
      diagnostics,
      sourceName,
      where,
      true
    );
    if (
      !intInRange(lifeMax, 0, 100000) || !intInRange(shield, 0, 100000) ||
      !intInRange(cost, 0, 100000000)
    ) {
      diagnostics.addError(diagAt(sourceName, where, "numeric field out of range"));
      entryOk = false;
    }
    if (hero.slug.empty()) {
      diagnostics.addError(diagAt(sourceName, where + ".slug", "must not be empty"));
      entryOk = false;
    }
    if (hero.name.empty()) {
      diagnostics.addError(diagAt(sourceName, where + ".name", "must not be empty"));
      entryOk = false;
    }
    if (!entryOk) {
      ok = false;
      continue;
    }
    hero.lifeMax = static_cast<int>(lifeMax);
    hero.shield = static_cast<int>(shield);
    hero.cost = static_cast<int>(cost);
    if (bySlug.count(hero.slug) != 0) {
      diagnostics.addError(diagAt(sourceName, where + ".slug", "duplicate hero slug"));
      ok = false;
      continue;
    }
    bySlug[hero.slug] = hero;
  }
  if (!ok) {
    return false;
  }
  _bySlug = std::move(bySlug);
  return true;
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
  hero.spriteW = 0;
  hero.spriteH = 0;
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
  DataDiagnostics diagnostics;
  loadFromJsonStrict(jsonStr, diagnostics, "<legacy loadFromJson>");
}

bool LevelRegistry::loadFromJsonStrict(
  const std::string& jsonStr, DataDiagnostics& diagnostics, const std::string& sourceName
) {
  json j;
  if (!parseJsonStrict(jsonStr, sourceName, diagnostics, j)) {
    return false;
  }
  if (!j.is_array() || j.empty()) {
    diagnostics.addError(diagAt(sourceName, "$", "expected non-empty level array"));
    return false;
  }
  std::vector<LevelData> levels;
  bool ok = true;
  size_t i = 0;
  for (auto& e : j) {
    std::string where = "$[" + std::to_string(i++) + "]";
    if (!e.is_object()) {
      diagnostics.addError(diagAt(sourceName, where, "expected object"));
      ok = false;
      continue;
    }
    LevelData level{};
    long long rows = 15;
    long long rates[5] = {100, 33, 33, 33, 1};
    bool entryOk = true;
    entryOk &= strictInt(e, "rows", rows, diagnostics, sourceName, where, true);
    entryOk &= strictInt(e, "monster_rate", rates[0], diagnostics, sourceName, where, true);
    entryOk &= strictInt(e, "shield_rate", rates[1], diagnostics, sourceName, where, true);
    entryOk &= strictInt(e, "heal_rate", rates[2], diagnostics, sourceName, where, true);
    entryOk &= strictInt(e, "gold_rate", rates[3], diagnostics, sourceName, where, true);
    entryOk &= strictInt(e, "item_rate", rates[4], diagnostics, sourceName, where, true);

    long long rateSum = 0;
    for (long long r : rates) {
      rateSum += r;
      if (r < 0 || r > 100000000LL) {
        diagnostics.addError(diagAt(sourceName, where, "rate out of range [0,100000000]"));
        entryOk = false;
      }
    }
    if (rateSum <= 0) {
      diagnostics.addError(diagAt(sourceName, where, "rates must have positive sum"));
      entryOk = false;
    }
    if (!intInRange(rows, 1, 100)) {
      diagnostics.addError(diagAt(sourceName, where + ".rows", "must be in [1,100]"));
      entryOk = false;
    }

    if (!e.contains("nb_cards_by_row")) {
      diagnostics.addError(
        diagAt(sourceName, where + ".nb_cards_by_row", "missing required object")
      );
      entryOk = false;
    } else if (e.contains("nb_cards_by_row")) {
      const auto& nb = e["nb_cards_by_row"];
      if (!nb.is_object()) {
        diagnostics.addError(diagAt(sourceName, where + ".nb_cards_by_row", "expected object"));
        entryOk = false;
      } else {
        for (auto& [k, v] : nb.items()) {
          if (!v.is_number_integer()) {
            diagnostics.addError(
              diagAt(sourceName, where + ".nb_cards_by_row." + k, "expected integer weight")
            );
            entryOk = false;
            continue;
          }
          long long key = 0;
          if (!parseStrictKey(k, key)) {
            diagnostics.addError(
              diagAt(sourceName, where + ".nb_cards_by_row", "bad key '" + k + "'")
            );
            entryOk = false;
            continue;
          }
          long long weight = v.get<long long>();
          if (key < 1 || key > 3 || weight < 0 || weight > 100000000LL) {
            diagnostics.addError(
              diagAt(sourceName, where + ".nb_cards_by_row." + k, "key must be 1..3, weight >= 0")
            );
            entryOk = false;
            continue;
          }
          level.nbCardsByRow[static_cast<int>(key)] = static_cast<int>(weight);
        }
        long long sum = 0;
        for (const auto& [k, v] : level.nbCardsByRow) {
          (void)k;
          sum += v;
        }
        if (
          !level.nbCardsByRow.empty() &&
          !(level.nbCardsByRow.count(1) && level.nbCardsByRow.count(2) &&
            level.nbCardsByRow.count(3))
        ) {
          diagnostics.addError(
            diagAt(sourceName, where + ".nb_cards_by_row", "keys 1, 2 and 3 are all required")
          );
          entryOk = false;
        }
        if (!level.nbCardsByRow.empty() && sum <= 0) {
          diagnostics.addError(
            diagAt(sourceName, where + ".nb_cards_by_row", "weights must have positive sum")
          );
          entryOk = false;
        }
      }
    }

    if (!e.contains("monster_values")) {
      diagnostics.addError(diagAt(sourceName, where + ".monster_values", "missing required array"));
      entryOk = false;
    } else if (e.contains("monster_values")) {
      const auto& mv = e["monster_values"];
      if (mv.is_array()) {
        if (mv.empty()) {
          diagnostics.addError(
            diagAt(sourceName, where + ".monster_values", "expected non-empty array")
          );
          entryOk = false;
        }
        for (const auto& entry : mv) {
          if (!entry.is_number_integer()) {
            diagnostics.addError(
              diagAt(sourceName, where + ".monster_values", "entries must be integers")
            );
            entryOk = false;
            break;
          }
          long long v = entry.get<long long>();
          if (!intInRange(v, 0, 100000)) {
            diagnostics.addError(
              diagAt(sourceName, where + ".monster_values", "entry out of range [0,100000]")
            );
            entryOk = false;
            break;
          }
          level.monsterValues.push_back(static_cast<int>(v));
        }
      } else if (mv.is_object()) {
        // Legacy object form: ruling is sorted keys as the value list.
        // No single legacy reading reproduces all six historical levels
        // (level 4 stored values, the rest stored keys) — compat shim
        // only; the canonical form is the array above.
        diagnostics.addWarning(diagAt(
          sourceName,
          where + ".monster_values",
          "legacy object form; sorted keys used — migrate to array"
        ));
        if (mv.empty()) {
          diagnostics.addError(
            diagAt(sourceName, where + ".monster_values", "expected non-empty object")
          );
          entryOk = false;
        }
        std::vector<int> keys;
        for (auto& [k, v] : mv.items()) {
          if (!v.is_number_integer() || !intInRange(v.get<long long>(), 0, 100000)) {
            diagnostics.addError(diagAt(
              sourceName, where + ".monster_values." + k, "legacy value must be int in [0,100000]"
            ));
            entryOk = false;
            continue;
          }
          long long keyValue = 0;
          if (!parseStrictKey(k, keyValue)) {
            diagnostics.addError(
              diagAt(sourceName, where + ".monster_values", "bad key '" + k + "'")
            );
            entryOk = false;
            continue;
          }
          keys.push_back(static_cast<int>(keyValue));
        }
        std::sort(keys.begin(), keys.end());
        level.monsterValues = keys;
      } else {
        diagnostics.addError(diagAt(sourceName, where + ".monster_values", "expected int array"));
        entryOk = false;
      }
    }

    if (!entryOk) {
      ok = false;
      continue;
    }
    level.rows = static_cast<int>(rows);
    level.monsterRate = static_cast<int>(rates[0]);
    level.shieldRate = static_cast<int>(rates[1]);
    level.healRate = static_cast<int>(rates[2]);
    level.goldRate = static_cast<int>(rates[3]);
    level.itemRate = static_cast<int>(rates[4]);
    levels.push_back(level);
  }
  if (!ok || levels.empty()) {
    return false;
  }
  _levels = std::move(levels);
  return true;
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
  }
  def.monsterValues = {1, 2, 3, 4, 5, 6, 7, 8, 9};
  return def;
}

LevelConfig LevelRegistry::toLevelConfig(int level) const {
  LevelData data = getLevel(level);
  LevelConfig config{};
  config.rows = data.rows;
  auto weight = [&data](int key, int fallback) {
    auto it = data.nbCardsByRow.find(key);
    return it == data.nbCardsByRow.end() ? fallback : it->second;
  };
  config.cardsPerRow = {weight(1, 10), weight(2, 15), weight(3, 75)};
  config.monsterRate = data.monsterRate;
  config.shieldRate = data.shieldRate;
  config.healRate = data.healRate;
  config.goldRate = data.goldRate;
  config.itemRate = data.itemRate;
  config.monsterValues = data.monsterValues;
  return config;
}

void BiomeRegistry::loadFromJson(const std::string& jsonStr) {
  DataDiagnostics diagnostics;
  loadFromJsonStrict(jsonStr, diagnostics, "<legacy loadFromJson>");
}

bool BiomeRegistry::loadFromJsonStrict(
  const std::string& jsonStr, DataDiagnostics& diagnostics, const std::string& sourceName
) {
  json j;
  if (!parseJsonStrict(jsonStr, sourceName, diagnostics, j)) {
    return false;
  }
  if (!j.is_array()) {
    diagnostics.addError(diagAt(sourceName, "$", "expected array"));
    return false;
  }
  if (j.empty()) {
    diagnostics.addError(diagAt(sourceName, "$", "expected non-empty array"));
    return false;
  }
  std::unordered_map<std::string, BiomeData> bySlug;
  bool ok = true;
  size_t i = 0;
  for (auto& e : j) {
    std::string where = "$[" + std::to_string(i++) + "]";
    if (!e.is_object()) {
      diagnostics.addError(diagAt(sourceName, where, "expected object"));
      ok = false;
      continue;
    }
    BiomeData biome{};
    long long level = 1;
    bool entryOk = true;
    entryOk &= strictString(e, "slug", biome.slug, diagnostics, sourceName, where, true);
    entryOk &= strictString(e, "name", biome.name, diagnostics, sourceName, where, true);
    entryOk &= strictInt(e, "level", level, diagnostics, sourceName, where, true);
    if (!intInRange(level, 1, 6)) {
      diagnostics.addError(diagAt(sourceName, where + ".level", "must be in [1,6]"));
      entryOk = false;
    }
    if (biome.slug.empty()) {
      diagnostics.addError(diagAt(sourceName, where + ".slug", "must not be empty"));
      entryOk = false;
    }
    if (biome.name.empty()) {
      diagnostics.addError(diagAt(sourceName, where + ".name", "must not be empty"));
      entryOk = false;
    }
    if (!entryOk) {
      ok = false;
      continue;
    }
    biome.level = static_cast<int>(level);
    if (bySlug.count(biome.slug) != 0) {
      diagnostics.addError(diagAt(sourceName, where + ".slug", "duplicate biome slug"));
      ok = false;
      continue;
    }
    bySlug[biome.slug] = biome;
  }
  if (!ok) {
    return false;
  }
  _bySlug = std::move(bySlug);
  return true;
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
  regs.cards.loadFromJsonStrict(
    readFile(assetPath("assets/data/cards.json")), regs.diagnostics, "assets/data/cards.json"
  );
  regs.items.loadFromJsonStrict(
    readFile(assetPath("assets/data/items.json")), regs.diagnostics, "assets/data/items.json"
  );
  regs.heroes.loadFromJsonStrict(
    readFile(assetPath("assets/data/heroes.json")), regs.diagnostics, "assets/data/heroes.json"
  );
  regs.levels.loadFromJsonStrict(
    readFile(assetPath("assets/data/levels.json")), regs.diagnostics, "assets/data/levels.json"
  );
  regs.biomes.loadFromJsonStrict(
    readFile(assetPath("assets/data/biomes.json")), regs.diagnostics, "assets/data/biomes.json"
  );
  return regs;
}

bool loadAllRegistriesStrict(AllRegistries& out, DataDiagnostics& diagnostics) {
  AllRegistries fresh;
  DataDiagnostics local;
  bool ok = true;
  ok &= fresh.cards.loadFromJsonStrict(
    readFile(assetPath("assets/data/cards.json")), local, "assets/data/cards.json"
  );
  ok &= fresh.items.loadFromJsonStrict(
    readFile(assetPath("assets/data/items.json")), local, "assets/data/items.json"
  );
  ok &= fresh.heroes.loadFromJsonStrict(
    readFile(assetPath("assets/data/heroes.json")), local, "assets/data/heroes.json"
  );
  ok &= fresh.levels.loadFromJsonStrict(
    readFile(assetPath("assets/data/levels.json")), local, "assets/data/levels.json"
  );
  ok &= fresh.biomes.loadFromJsonStrict(
    readFile(assetPath("assets/data/biomes.json")), local, "assets/data/biomes.json"
  );
  diagnostics.merge(local);
  if (!ok) {
    return false; // `out` keeps last-good registries untouched
  }
  fresh.diagnostics = local;
  out = std::move(fresh);
  return true;
}

void enrichBoard(
  std::vector<std::vector<CardSlot>>& board,
  const CardRegistry& cards,
  const ItemRegistry& items,
  const std::string& biome
) {
  // Board-content hash for generic item resolution (T043): computed once
  // before any mutation so every generic item slot on this board picks a
  // deterministic registry item. Resolution is idempotent — resolved
  // slugs are specific on later re-enrichment calls and pass through.
  auto mixHash = [](uint64_t hash, uint64_t value) {
    hash ^= value + 0x9e3779b97f4a7c15ULL + (hash << 6) + (hash >> 2);
    return hash;
  };
  uint64_t boardHash = 1469598103934665603ULL;
  for (const auto& rowSlots : board) {
    for (const auto& slot : rowSlots) {
      const Card& card = slot.card;
      boardHash = mixHash(
        boardHash,
        static_cast<uint64_t>(static_cast<int>(card.cardType)) * 31 +
          static_cast<uint64_t>(static_cast<uint32_t>(card.value)) * 131 +
          static_cast<uint64_t>(static_cast<uint32_t>(card.spriteX)) * 7 +
          static_cast<uint64_t>(static_cast<uint32_t>(card.spriteW)) + (slot.placed ? 1 : 0) * 17 +
          (slot.consumed ? 2 : 0) * 19
      );
      for (char ch : card.slug) {
        boardHash = mixHash(boardHash, static_cast<unsigned char>(ch));
      }
    }
  }

  int rowIndex = 0;
  for (auto& row : board) {
    int colIndex = 0;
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
          c.visualSlug = enriched.visualSlug;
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
          c.visualSlug = enriched.visualSlug;
        }
        break;
      }
      case CardType::Item:
      case CardType::Drop: {
        // Generic board item cards (slug "item" or empty, from generation)
        // resolve to a real registry item (T043, web get_random_card):
        // deterministic pick from the board hash + slot position.
        if (
          c.cardType == CardType::Item && (c.slug.empty() || c.slug == std::string(Cards::Item))
        ) {
          uint64_t slotHash =
            mixHash(boardHash, static_cast<uint64_t>(rowIndex * 3 + colIndex + 1));
          std::string resolved = items.slugForHash(slotHash);
          if (!resolved.empty()) {
            c.slug = resolved;
          }
        }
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
            c.visualSlug = enriched.visualSlug;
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
        // Place/biome/end slugs carry no registry sprite entries; their
        // 32x32 atlas rects are pinned in sprite_rects.h (T041, web CSS).
        const SpriteRects::RectI* rect = nullptr;
        if (c.slug == Cards::Chest) {
          rect = &SpriteRects::Cards::Chest;
        } else if (c.slug == Cards::GoldenChest) {
          rect = &SpriteRects::Cards::GoldenChest;
        } else if (c.slug == Cards::Forest) {
          rect = &SpriteRects::Cards::Forest;
        } else if (c.slug == Cards::Desert) {
          rect = &SpriteRects::Cards::Desert;
        } else if (c.slug == Cards::Cave) {
          rect = &SpriteRects::Cards::Cave;
        } else if (c.slug == Cards::EnchantedLands) {
          rect = &SpriteRects::Cards::EnchantedLands;
        } else if (c.slug == Cards::Abyss) {
          rect = &SpriteRects::Cards::Abyss;
        } else if (c.slug == Cards::Underworld) {
          rect = &SpriteRects::Cards::Underworld;
        } else if (c.slug == Cards::End) {
          rect = &SpriteRects::Cards::End;
        }
        if (rect != nullptr) {
          c.spriteX = rect->x;
          c.spriteY = rect->y;
          c.spriteW = rect->w;
          c.spriteH = rect->h;
          c.visualSlug = c.slug;
        }
        break;
      }
      default:
        break;
      }
      ++colIndex;
    }
    ++rowIndex;
  }
}

} // namespace game::data
