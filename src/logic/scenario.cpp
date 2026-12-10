// src/logic/scenario.cpp — Deterministic scenario parsing and application
#include "logic/scenario.h"

#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace game::logic {

namespace {

std::string pathOf(const std::string& source, const std::string& what) {
  return source + ": " + what;
}

bool readIntField(
  const json& obj,
  const char* key,
  int& out,
  ScenarioDiagnostics& diagnostics,
  const std::string& source,
  const std::string& prefix = "$"
) {
  if (!obj.contains(key)) {
    return true; // optional field absent
  }
  const auto& value = obj[key];
  if (!value.is_number_integer()) {
    diagnostics.addError(pathOf(source, prefix + "." + key + " expected integer"));
    return false;
  }
  long long v = value.get<long long>();
  if (v < -2147483648LL || v > 2147483647LL) {
    diagnostics.addError(pathOf(source, prefix + "." + key + " out of int range"));
    return false;
  }
  out = static_cast<int>(v);
  return true;
}

// Seeds are uint32_t (full range), unlike the int fields above.
bool readSeedField(
  const json& obj, uint32_t& out, ScenarioDiagnostics& diagnostics, const std::string& source
) {
  if (!obj.contains("seed")) {
    return true;
  }
  const auto& value = obj["seed"];
  if (!value.is_number_integer() && !value.is_number_unsigned()) {
    diagnostics.addError(pathOf(source, "$.seed expected integer"));
    return false;
  }
  long long v = value.get<long long>();
  if (v < 0 || v > 4294967295LL) {
    diagnostics.addError(pathOf(source, "$.seed must be in [0,4294967295]"));
    return false;
  }
  out = static_cast<uint32_t>(v);
  return true;
}

bool readStringField(
  const json& obj,
  const char* key,
  std::string& out,
  ScenarioDiagnostics& diagnostics,
  const std::string& source,
  const std::string& prefix = "$"
) {
  if (!obj.contains(key)) {
    return true;
  }
  const auto& value = obj[key];
  if (!value.is_string()) {
    diagnostics.addError(pathOf(source, prefix + "." + key + " expected string"));
    return false;
  }
  out = value.get<std::string>();
  return true;
}

bool parseCardObject(
  const json& obj,
  Card& out,
  ScenarioDiagnostics& diagnostics,
  const std::string& source,
  const std::string& where
) {
  if (!obj.is_object()) {
    diagnostics.addError(pathOf(source, where + " expected object"));
    return false;
  }
  std::string typeText;
  if (!readStringField(obj, "type", typeText, diagnostics, source, where)) {
    return false;
  }
  if (typeText.empty()) {
    diagnostics.addError(pathOf(source, where + ".type is required"));
    return false;
  }
  auto type = cardTypeFromScenarioString(typeText);
  if (!type.has_value()) {
    diagnostics.addError(pathOf(source, where + ".type unknown card type '" + typeText + "'"));
    return false;
  }
  out.cardType = type.value();
  int value = 0;
  if (!readIntField(obj, "value", value, diagnostics, source, where)) {
    return false;
  }
  if (value < -100000 || value > 100000) {
    diagnostics.addError(pathOf(source, where + ".value out of range [-100000,100000]"));
    return false;
  }
  out.value = value;
  if (!readStringField(obj, "slug", out.slug, diagnostics, source, where)) {
    return false;
  }
  if (!readStringField(obj, "name", out.name, diagnostics, source, where)) {
    return false;
  }
  if (!readStringField(obj, "description", out.description, diagnostics, source, where)) {
    return false;
  }
  if (obj.contains("sprite")) {
    const auto& sp = obj["sprite"];
    if (!sp.is_object()) {
      diagnostics.addError(pathOf(source, where + ".sprite expected object"));
      return false;
    }
    int sx = 0;
    int sy = 0;
    int sw = 0;
    int sh = 0;
    readIntField(sp, "x", sx, diagnostics, source, where + ".sprite");
    readIntField(sp, "y", sy, diagnostics, source, where + ".sprite");
    readIntField(sp, "w", sw, diagnostics, source, where + ".sprite");
    readIntField(sp, "h", sh, diagnostics, source, where + ".sprite");
    out.spriteX = sx;
    out.spriteY = sy;
    out.spriteW = sw;
    out.spriteH = sh;
  }
  return true;
}

} // anonymous namespace

std::optional<CardType> cardTypeFromScenarioString(const std::string& text) {
  if (text == "monster") {
    return CardType::Monster;
  }
  if (text == "shield") {
    return CardType::Shield;
  }
  if (text == "heal") {
    return CardType::Heal;
  }
  if (text == "gold") {
    return CardType::Gold;
  }
  if (text == "item") {
    return CardType::Item;
  }
  if (text == "drop") {
    return CardType::Drop;
  }
  if (text == "place") {
    return CardType::Place;
  }
  if (text == "biome") {
    return CardType::Biome;
  }
  if (text == "end") {
    return CardType::EndCard;
  }
  return std::nullopt;
}

std::string cardTypeToScenarioString(CardType type) {
  switch (type) {
  case CardType::Monster:
    return "monster";
  case CardType::Shield:
    return "shield";
  case CardType::Heal:
    return "heal";
  case CardType::Gold:
    return "gold";
  case CardType::Item:
    return "item";
  case CardType::Drop:
    return "drop";
  case CardType::Place:
    return "place";
  case CardType::Biome:
    return "biome";
  case CardType::EndCard:
    return "end";
  }
  return "item";
}

bool parseScenario(
  const std::string& jsonStr,
  Scenario& out,
  ScenarioDiagnostics& diagnostics,
  const std::string& sourceName
) {
  Scenario parsed;
  json doc = json::parse(jsonStr, nullptr, false);
  if (doc.is_discarded()) {
    diagnostics.addError(pathOf(sourceName, "malformed JSON"));
    return false;
  }
  if (!doc.is_object()) {
    diagnostics.addError(pathOf(sourceName, "$ expected object"));
    return false;
  }

  bool valid = true;
  valid &= readStringField(doc, "name", parsed.name, diagnostics, sourceName);
  valid &= readStringField(doc, "hero", parsed.heroSlug, diagnostics, sourceName);
  valid &= readIntField(doc, "level", parsed.level, diagnostics, sourceName);
  if (parsed.level < 1 || parsed.level > 6) {
    diagnostics.addError(pathOf(sourceName, "$.level must be in [1,6] (MAX_LEVEL for v1)"));
    valid = false;
  }

  if (doc.contains("seed")) {
    uint32_t seedValue = 0;
    if (readSeedField(doc, seedValue, diagnostics, sourceName)) {
      parsed.hasSeed = true;
      parsed.seed = seedValue;
    } else {
      valid = false;
    }
  }

  if (doc.contains("starting_items")) {
    parsed.hasStartingItems = true;
    const auto& arr = doc["starting_items"];
    if (!arr.is_array()) {
      diagnostics.addError(pathOf(sourceName, "$.starting_items expected array of strings"));
      valid = false;
    } else {
      for (const auto& entry : arr) {
        if (!entry.is_string()) {
          diagnostics.addError(pathOf(sourceName, "$.starting_items entries must be strings"));
          valid = false;
          break;
        }
        parsed.startingItems.push_back(entry.get<std::string>());
      }
    }
  }

  if (doc.contains("player")) {
    const auto& player = doc["player"];
    if (!player.is_object()) {
      diagnostics.addError(pathOf(sourceName, "$.player expected object"));
      valid = false;
    } else {
      int hp = -1;
      int shield = -1;
      int gold = -1;
      valid &= readIntField(player, "health", hp, diagnostics, sourceName, "$.player");
      valid &= readIntField(player, "shield", shield, diagnostics, sourceName, "$.player");
      valid &= readIntField(player, "gold", gold, diagnostics, sourceName, "$.player");
      parsed.playerHealth = hp;
      parsed.playerShield = shield;
      parsed.playerGold = gold;
      for (int v : {hp, shield, gold}) {
        if (v < 0 && v != -1) {
          diagnostics.addError(pathOf(sourceName, "$.player values must be >= 0"));
          valid = false;
          break;
        }
      }
    }
  }

  valid &= readStringField(doc, "biome", parsed.biome, diagnostics, sourceName);
  valid &= readStringField(doc, "chest_type", parsed.chestType, diagnostics, sourceName);
  if (doc.contains("in_chest")) {
    if (!doc["in_chest"].is_boolean()) {
      diagnostics.addError(pathOf(sourceName, "$.in_chest expected boolean"));
      valid = false;
    } else {
      parsed.inChest = doc["in_chest"].get<bool>();
    }
  }

  if (doc.contains("board_mode")) {
    std::string mode;
    valid &= readStringField(doc, "board_mode", mode, diagnostics, sourceName);
    parsed.boardMode = mode;
    if (mode != "generated" && mode != "generated-with-overrides" && mode != "scripted") {
      diagnostics.addError(
        pathOf(sourceName, "$.board_mode must be generated|generated-with-overrides|scripted")
      );
      valid = false;
    }
  }

  if (doc.contains("level_config_overrides") && parsed.boardMode == "generated") {
    diagnostics.addWarning(
      pathOf(sourceName, "$.level_config_overrides present but board_mode is generated")
    );
  }

  if (doc.contains("level_config_overrides")) {
    const auto& ov = doc["level_config_overrides"];
    if (!ov.is_object()) {
      diagnostics.addError(pathOf(sourceName, "$.level_config_overrides expected object"));
      valid = false;
    } else {
      LevelConfig cfg{};
      cfg.rows = 15;
      cfg.cardsPerRow = {10, 15, 75};
      cfg.monsterRate = 0;
      cfg.shieldRate = 0;
      cfg.healRate = 0;
      cfg.goldRate = 0;
      cfg.itemRate = 0;
      bool ovValid = true;
      ovValid &=
        readIntField(ov, "rows", cfg.rows, diagnostics, sourceName, "$.level_config_overrides");
      ovValid &= readIntField(
        ov, "monster_rate", cfg.monsterRate, diagnostics, sourceName, "$.level_config_overrides"
      );
      ovValid &= readIntField(
        ov, "shield_rate", cfg.shieldRate, diagnostics, sourceName, "$.level_config_overrides"
      );
      ovValid &= readIntField(
        ov, "heal_rate", cfg.healRate, diagnostics, sourceName, "$.level_config_overrides"
      );
      ovValid &= readIntField(
        ov, "gold_rate", cfg.goldRate, diagnostics, sourceName, "$.level_config_overrides"
      );
      ovValid &= readIntField(
        ov, "item_rate", cfg.itemRate, diagnostics, sourceName, "$.level_config_overrides"
      );
      if (ov.contains("cards_per_row")) {
        const auto& cpr = ov["cards_per_row"];
        if (!cpr.is_array() || cpr.size() != 3) {
          diagnostics.addError(
            pathOf(sourceName, "$.level_config_overrides.cards_per_row expected [3 ints]")
          );
          ovValid = false;
        } else {
          for (size_t i = 0; i < 3; ++i) {
            if (!cpr[i].is_number_integer()) {
              diagnostics.addError(pathOf(
                sourceName, "$.level_config_overrides.cards_per_row entries must be integers"
              ));
              ovValid = false;
              break;
            }
            long long entryValue = cpr[i].get<long long>();
            if (entryValue < 0 || entryValue > 1000000) {
              diagnostics.addError(pathOf(
                sourceName, "$.level_config_overrides.cards_per_row entries must be in [0,1000000]"
              ));
              ovValid = false;
              break;
            }
            cfg.cardsPerRow[i] = static_cast<int>(entryValue);
          }
        }
      }
      if (ov.contains("monster_values")) {
        const auto& mv = ov["monster_values"];
        if (!mv.is_array()) {
          diagnostics.addError(
            pathOf(sourceName, "$.level_config_overrides.monster_values expected int array")
          );
          ovValid = false;
        } else {
          cfg.monsterValues.clear();
          for (const auto& entry : mv) {
            if (!entry.is_number_integer()) {
              diagnostics.addError(
                pathOf(sourceName, "$.level_config_overrides.monster_values must be integers")
              );
              ovValid = false;
              break;
            }
            long long entryValue = entry.get<long long>();
            if (entryValue < 0 || entryValue > 100000) {
              diagnostics.addError(pathOf(
                sourceName, "$.level_config_overrides.monster_values entries must be in [0,100000]"
              ));
              ovValid = false;
              break;
            }
            cfg.monsterValues.push_back(static_cast<int>(entryValue));
          }
        }
      }
      if (cfg.rows < 1 || cfg.rows > 100) {
        diagnostics.addError(
          pathOf(sourceName, "$.level_config_overrides.rows must be in [1,100]")
        );
        ovValid = false;
      }
      long long rateSum = static_cast<long long>(cfg.monsterRate) + cfg.shieldRate + cfg.healRate +
                          cfg.goldRate + cfg.itemRate;
      if (
        cfg.monsterRate < 0 || cfg.shieldRate < 0 || cfg.healRate < 0 || cfg.goldRate < 0 ||
        cfg.itemRate < 0 || rateSum <= 0 || cfg.monsterRate > 1000000 || cfg.shieldRate > 1000000 ||
        cfg.healRate > 1000000 || cfg.goldRate > 1000000 || cfg.itemRate > 1000000
      ) {
        diagnostics.addError(pathOf(
          sourceName, "$.level_config_overrides rates must be in [0,1000000] with positive sum"
        ));
        ovValid = false;
      }
      // Subsets other code paths actually draw from: first-row picks exclude
      // monsters; spawnLoot excludes item_rate. Both must stay non-degenerate.
      long long firstRowSum =
        static_cast<long long>(cfg.shieldRate) + cfg.healRate + cfg.goldRate + cfg.itemRate;
      long long lootSum =
        static_cast<long long>(cfg.monsterRate) + cfg.shieldRate + cfg.healRate + cfg.goldRate;
      if (firstRowSum <= 0 || lootSum <= 0) {
        diagnostics.addError(pathOf(
          sourceName,
          "$.level_config_overrides first-row and spawn-loot rate subsets must have positive sum"
        ));
        ovValid = false;
      }
      long long cprSum =
        static_cast<long long>(cfg.cardsPerRow[0]) + cfg.cardsPerRow[1] + cfg.cardsPerRow[2];
      if (
        cfg.cardsPerRow[0] < 0 || cfg.cardsPerRow[1] < 0 || cfg.cardsPerRow[2] < 0 || cprSum <= 0
      ) {
        diagnostics.addError(pathOf(
          sourceName, "$.level_config_overrides.cards_per_row must be >= 0 with positive sum"
        ));
        ovValid = false;
      }
      if (ovValid) {
        parsed.levelConfigOverrides = cfg;
      } else {
        valid = false;
      }
    }
  }

  if (doc.contains("operations")) {
    const auto& ops = doc["operations"];
    if (!ops.is_array()) {
      diagnostics.addError(pathOf(sourceName, "$.operations expected array"));
      valid = false;
    } else {
      size_t index = 0;
      for (const auto& entry : ops) {
        std::string where = "$.operations[" + std::to_string(index++) + "]";
        ScenarioOp op;
        if (!entry.is_object()) {
          diagnostics.addError(pathOf(sourceName, where + " expected object"));
          valid = false;
          continue;
        }
        if (!readStringField(entry, "op", op.op, diagnostics, sourceName, where)) {
          valid = false;
          continue;
        }
        if (
          op.op != "set" && op.op != "clear" && op.op != "consume" && op.op != "replace" &&
          op.op != "addItem" && op.op != "removeItem"
        ) {
          diagnostics.addError(pathOf(sourceName, where + ".op unknown operation '" + op.op + "'"));
          valid = false;
          continue;
        }
        bool opValid = true;
        opValid &= readIntField(entry, "row", op.row, diagnostics, sourceName, where);
        opValid &= readIntField(entry, "col", op.col, diagnostics, sourceName, where);
        bool isItemOp = (op.op == "addItem" || op.op == "removeItem");
        if (!isItemOp) {
          if (!entry.contains("row") || !entry.contains("col")) {
            diagnostics.addError(pathOf(sourceName, where + " row/col are required"));
            opValid = false;
          } else if (op.row < 0 || op.col < 0) {
            diagnostics.addError(pathOf(sourceName, where + " row/col must be >= 0"));
            opValid = false;
          }
        }
        if (entry.contains("card")) {
          opValid &=
            parseCardObject(entry["card"], op.card, diagnostics, sourceName, where + ".card");
        } else if (op.op == "set" || op.op == "replace") {
          diagnostics.addError(pathOf(sourceName, where + ".card is required for set/replace"));
          opValid = false;
        }
        if (entry.contains("item")) {
          opValid &= readStringField(entry, "item", op.itemSlug, diagnostics, sourceName, where);
        }
        if ((op.op == "addItem" || op.op == "removeItem") && op.itemSlug.empty()) {
          diagnostics.addError(pathOf(sourceName, where + ".item is required"));
          opValid = false;
        }
        if (opValid) {
          parsed.operations.push_back(op);
        } else {
          valid = false;
        }
      }
    }
  }

  if (!valid) {
    return false;
  }
  out = parsed;
  return true;
}

std::string scenarioToJson(const Scenario& scenario) {
  json doc;
  doc["name"] = scenario.name;
  doc["hero"] = scenario.heroSlug;
  doc["level"] = scenario.level;
  if (scenario.hasSeed || scenario.seed != 0) {
    doc["seed"] = scenario.seed;
  }
  if (scenario.hasStartingItems) {
    doc["starting_items"] = scenario.startingItems;
  }
  json player = json::object();
  if (scenario.playerHealth >= 0) {
    player["health"] = scenario.playerHealth;
  }
  if (scenario.playerShield >= 0) {
    player["shield"] = scenario.playerShield;
  }
  if (scenario.playerGold >= 0) {
    player["gold"] = scenario.playerGold;
  }
  if (!player.empty()) {
    doc["player"] = player;
  }
  if (!scenario.biome.empty()) {
    doc["biome"] = scenario.biome;
  }
  doc["in_chest"] = scenario.inChest;
  if (!scenario.chestType.empty()) {
    doc["chest_type"] = scenario.chestType;
  }
  doc["board_mode"] = scenario.boardMode;
  if (scenario.levelConfigOverrides.has_value()) {
    const auto& cfg = scenario.levelConfigOverrides.value();
    json ov;
    ov["rows"] = cfg.rows;
    ov["cards_per_row"] = {cfg.cardsPerRow[0], cfg.cardsPerRow[1], cfg.cardsPerRow[2]};
    ov["monster_rate"] = cfg.monsterRate;
    ov["shield_rate"] = cfg.shieldRate;
    ov["heal_rate"] = cfg.healRate;
    ov["gold_rate"] = cfg.goldRate;
    ov["item_rate"] = cfg.itemRate;
    ov["monster_values"] = cfg.monsterValues;
    doc["level_config_overrides"] = ov;
  }
  json ops = json::array();
  for (const auto& op : scenario.operations) {
    json entry;
    entry["op"] = op.op;
    entry["row"] = op.row;
    entry["col"] = op.col;
    if (op.op == "set" || op.op == "replace") {
      json card;
      card["type"] = cardTypeToScenarioString(op.card.cardType);
      card["value"] = op.card.value;
      card["slug"] = op.card.slug;
      if (!op.card.name.empty()) {
        card["name"] = op.card.name;
      }
      if (!op.card.description.empty()) {
        card["description"] = op.card.description;
      }
      if (
        op.card.spriteW > 0 || op.card.spriteH > 0 || op.card.spriteX != 0 || op.card.spriteY != 0
      ) {
        card["sprite"] = {
          {"x", op.card.spriteX},
          {"y", op.card.spriteY},
          {"w", op.card.spriteW},
          {"h", op.card.spriteH}
        };
      }
      entry["card"] = card;
    }
    if (!op.itemSlug.empty()) {
      entry["item"] = op.itemSlug;
    }
    ops.push_back(entry);
  }
  doc["operations"] = ops;
  return doc.dump(2);
}

bool applyScenarioOperations(
  const Scenario& scenario, GameState& state, ScenarioDiagnostics& diagnostics
) {
  size_t index = 0;
  for (const auto& op : scenario.operations) {
    std::string where = "operations[" + std::to_string(index++) + "] (" + op.op + ")";
    bool isItemOp = (op.op == "addItem" || op.op == "removeItem");
    if (isItemOp) {
      if (op.op == "addItem") {
        // Registry-free append: callers that own registries pre-resolve item
        // cards; a minimal slug card keeps pure-logic application usable.
        // GameScreen::debugApplyScenario replaces this with the enriched
        // registry card and enforces allowMultiple there.
        state.player.inventory.items.push_back(
          Card{op.itemSlug, CardType::Item, 0, op.itemSlug, "", 0, 0, 0, 0, ""}
        );
      } else {
        bool removed = false;
        auto& items = state.player.inventory.items;
        for (auto it = items.begin(); it != items.end(); ++it) {
          if (it->slug == op.itemSlug) {
            items.erase(it);
            removed = true;
            break;
          }
        }
        if (!removed) {
          diagnostics.addWarning(where + ": item '" + op.itemSlug + "' not in inventory");
        }
      }
      continue;
    }

    if (
      op.row < 0 || op.row >= static_cast<int>(state.board.size()) || op.col < 0 ||
      op.col >= static_cast<int>(state.board[static_cast<size_t>(op.row)].size())
    ) {
      diagnostics.addError(where + ": row/col out of range");
      return false;
    }
    CardSlot& slot = state.board[static_cast<size_t>(op.row)][static_cast<size_t>(op.col)];
    if (op.op == "set" || op.op == "replace") {
      // Permissive by design (documented): set and replace are identical at
      // this layer; the GameScreen path layers rollback atomicity on top.
      slot.card = op.card;
      slot.placed = true;
      slot.consumed = false;
      slot.revealed = false;
    } else if (op.op == "clear") {
      slot.card = Card{"", CardType::Monster, 0, "", "", 0, 0, 0, 0, ""};
      slot.placed = false;
      slot.consumed = false;
      slot.revealed = false;
    } else if (op.op == "consume") {
      if (!slot.placed) {
        diagnostics.addError(where + ": cannot consume an empty slot");
        return false;
      }
      slot.consumed = true;
    } else {
      diagnostics.addError(where + ": unknown operation '" + op.op + "'");
      return false;
    }
  }
  return true;
}

} // namespace game::logic
