// src/logic/account.cpp — Account save/load, hero unlock, gold economy implementations
#include "logic/account.h"

#include "core/json_keys.h"
#include "core/slugs.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace game::logic {

using namespace game;

namespace {

json heroToJson(const HeroSave& hero) {
  json j;
  j[std::string(JsonKeys::Slug)] = hero.slug;
  j[std::string(JsonKeys::Locked)] = hero.locked;
  j[std::string(JsonKeys::Life)] = hero.life;
  j[std::string(JsonKeys::LifeMax)] = hero.lifeMax;
  j[std::string(JsonKeys::Shield)] = hero.shield;
  j[std::string(JsonKeys::Gold)] = hero.gold;
  j[std::string(JsonKeys::Bag)] = hero.bag;
  j[std::string(JsonKeys::Cost)] = hero.cost;
  return j;
}

HeroSave jsonToHero(const json& j) {
  HeroSave hero;
  hero.slug = j.value(std::string(JsonKeys::Slug), "");
  hero.locked = j.value(std::string(JsonKeys::Locked), true);
  hero.life = j.value(std::string(JsonKeys::Life), 0);
  hero.lifeMax = j.value(std::string(JsonKeys::LifeMax), 0);
  hero.shield = j.value(std::string(JsonKeys::Shield), 0);
  hero.gold = j.value(std::string(JsonKeys::Gold), 0);
  hero.bag = j.value(std::string(JsonKeys::Bag), std::vector<std::string>{});
  hero.cost = j.value(std::string(JsonKeys::Cost), 0);
  return hero;
}

} // anonymous namespace

Account createDefaultAccount() {
  Account account;
  account.gold = 0;
  account.language = Lang::English;

  auto makeHero = [](
                    std::string_view slug,
                    int lifeMax,
                    int shield,
                    int cost,
                    bool locked,
                    std::vector<std::string> bag
                  ) {
    HeroSave h;
    h.slug = std::string(slug);
    h.lifeMax = lifeMax;
    h.life = lifeMax;
    h.shield = shield;
    h.cost = cost;
    h.locked = locked;
    h.gold = 0;
    h.bag = std::move(bag);
    return h;
  };

  account.heroes.push_back(makeHero(
    Heroes::HeadlessKnight, 15, 0, 0, false, {std::string(Cards::Map), std::string(Cards::Apple)}
  ));
  account.heroes.push_back(makeHero(
    Heroes::Thief,
    12,
    0,
    50,
    true,
    {std::string(Cards::InvisibilityCloak), std::string(Cards::MonsterEye)}
  ));
  account.heroes.push_back(
    makeHero(Heroes::Harpy, 15, 0, 100, true, {std::string(Cards::RingOfVitality)})
  );
  account.heroes.push_back(makeHero(
    Heroes::Warrior,
    10,
    10,
    200,
    true,
    {std::string(Cards::ShinyShield), std::string(Cards::Emerald)}
  ));

  return account;
}

std::string saveAccount(const Account& account) {
  json j;
  j[std::string(JsonKeys::Gold)] = account.gold;
  j[std::string(JsonKeys::Config)][std::string(JsonKeys::Lang)] = account.language;
  json heroesArr = json::array();
  for (const auto& hero : account.heroes) {
    heroesArr.push_back(heroToJson(hero));
  }
  j[std::string(JsonKeys::Collection)][std::string(JsonKeys::Heroes)] = heroesArr;
  j[std::string(JsonKeys::Collection)][std::string(JsonKeys::Cards)] = json::array();
  return j.dump(2);
}

namespace {

bool jsonIntInRange(const json& value) {
  // NOTE: is_number_integer() is also true for unsigned storage in nlohmann,
  // so the unsigned check must come first (else UINT64_MAX wraps to -1).
  if (value.is_number_unsigned()) {
    const auto n = value.get<json::number_unsigned_t>();
    return n <= static_cast<json::number_unsigned_t>(std::numeric_limits<int>::max());
  }
  if (value.is_number_integer()) {
    const auto n = value.get<json::number_integer_t>();
    return n >= static_cast<json::number_integer_t>(std::numeric_limits<int>::min()) &&
           n <= static_cast<json::number_integer_t>(std::numeric_limits<int>::max());
  }
  return false;
}

bool hasJsonKey(const json& object, const std::string& key) {
  return object.is_object() && object.find(key) != object.end();
}

bool requiredString(const json& object, const std::string& key) {
  if (!hasJsonKey(object, key) || !(*object.find(key)).is_string()) {
    return false;
  }
  // Reject parsed U+0000 too (raw-text scan alone misses "" escapes).
  return (*object.find(key)).get<std::string>().find('\0') == std::string::npos;
}

bool requiredInt(const json& object, const std::string& key) {
  return hasJsonKey(object, key) && jsonIntInRange(*object.find(key));
}

bool requiredBool(const json& object, const std::string& key) {
  return hasJsonKey(object, key) && (*object.find(key)).is_boolean();
}

bool requiredStringArray(const json& object, const std::string& key) {
  if (!hasJsonKey(object, key) || !(*object.find(key)).is_array()) {
    return false;
  }
  for (const auto& item : *object.find(key)) {
    if (!item.is_string() || item.get<std::string>().find('\0') != std::string::npos) {
      return false;
    }
  }
  return true;
}

} // anonymous namespace

AccountJsonStatus classifyAccountJson(const std::string& jsonStr) {
  if (jsonStr.find('\0') != std::string::npos) {
    return AccountJsonStatus::Invalid;
  }

  const json j = json::parse(jsonStr, nullptr, false);
  if (j.is_discarded() || !j.is_object()) {
    return AccountJsonStatus::Invalid;
  }

  bool complete = true;

  if (!requiredInt(j, std::string(JsonKeys::Gold))) {
    complete = false;
  }

  const std::string configKey = std::string(JsonKeys::Config);
  if (!hasJsonKey(j, configKey) || !(*j.find(configKey)).is_object()) {
    complete = false;
  } else {
    const json& config = *j.find(configKey);
    if (!requiredString(config, std::string(JsonKeys::Lang))) {
      complete = false;
    }
  }

  const std::string collectionKey = std::string(JsonKeys::Collection);
  if (!hasJsonKey(j, collectionKey) || !(*j.find(collectionKey)).is_object()) {
    complete = false;
  } else {
    const json& collection = *j.find(collectionKey);
    const std::string heroesKey = std::string(JsonKeys::Heroes);
    const std::string cardsKey = std::string(JsonKeys::Cards);

    if (!requiredStringArray(collection, cardsKey)) {
      complete = false;
    }
    if (!hasJsonKey(collection, heroesKey) || !(*collection.find(heroesKey)).is_array()) {
      complete = false;
    } else if ((*collection.find(heroesKey)).empty()) {
      // An empty hero list is a lockout (no heroes to play, re-saved forever);
      // treat as Partial so the original is preserved for manual recovery.
      complete = false;
    } else {
      for (const auto& hero : *collection.find(heroesKey)) {
        if (!hero.is_object()) {
          complete = false;
          continue;
        }

        if (
          !requiredString(hero, std::string(JsonKeys::Slug)) ||
          hero.value(std::string(JsonKeys::Slug), "").empty() ||
          !requiredBool(hero, std::string(JsonKeys::Locked)) ||
          !requiredInt(hero, std::string(JsonKeys::Life)) ||
          !requiredInt(hero, std::string(JsonKeys::LifeMax)) ||
          !requiredInt(hero, std::string(JsonKeys::Shield)) ||
          !requiredInt(hero, std::string(JsonKeys::Gold)) ||
          !requiredStringArray(hero, std::string(JsonKeys::Bag)) ||
          !requiredInt(hero, std::string(JsonKeys::Cost))
        ) {
          complete = false;
        }
      }
    }
  }

  return complete ? AccountJsonStatus::Valid : AccountJsonStatus::Partial;
}

Account loadAccount(const std::string& jsonStr) {
  try {
    json j = json::parse(jsonStr);
    Account account;
    account.gold = j.value(std::string(JsonKeys::Gold), 0);
    account.language = j.value(std::string(JsonKeys::Config), json::object())
                         .value(std::string(JsonKeys::Lang), std::string(Lang::English));
    auto heroes = j.value(std::string(JsonKeys::Collection), json::object())
                    .value(std::string(JsonKeys::Heroes), json::array());
    for (const auto& h : heroes) {
      account.heroes.push_back(jsonToHero(h));
    }
    return account;
  } catch (...) {
    return createDefaultAccount();
  }
}

bool unlockHero(HeroSave& hero, Account& account) {
  if (!hero.locked) {
    return false;
  }
  if (hero.cost > account.gold) {
    return false;
  }
  account.gold -= hero.cost;
  hero.locked = false;
  return true;
}

bool spendGold(Account& account, int amount) {
  if (amount <= 0 || amount > account.gold) {
    return false;
  }
  account.gold -= amount;
  return true;
}

void addGold(Account& account, int amount) {
  if (amount > 0) {
    account.gold += amount;
  }
}

} // namespace game::logic
