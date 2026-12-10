// src/data/test_game_data.cpp — Unit tests for JSON data loading
#include "core/slugs.h"
#include "data/game_data.h"
#include "doctest/doctest.h"
#include "logic/board_gen.h"
#include "logic/level_config.h"

#include <random>

using namespace game;
using namespace game::data;

TEST_CASE("CardRegistry: loadFromJson and getCard shields") {
  CardRegistry reg;
  reg.loadFromJson(readFile("assets/data/cards.json"));

  SUBCASE("wooden-shield value 1") {
    Card c = reg.getCard(CardType::Shield, 1);
    CHECK(c.slug == "wooden-shield");
    CHECK(c.value == 1);
    CHECK(c.name == "Wooden shield");
    CHECK(c.spriteW == 32);
  }

  SUBCASE("wooden-shield value 2") {
    Card c = reg.getCard(CardType::Shield, 2);
    CHECK(c.slug == "wooden-shield");
    CHECK(c.value == 2);
  }

  SUBCASE("reinforced-shield value 7") {
    Card c = reg.getCard(CardType::Shield, 7);
    CHECK(c.slug == "reinforced-shield");
    CHECK(c.value == 7);
    CHECK(c.name == "Reinforced shield");
  }

  SUBCASE("legendary-shield value 9") {
    Card c = reg.getCard(CardType::Shield, 9);
    CHECK(c.slug == "legendary-shield");
    CHECK(c.value == 9);
  }

  SUBCASE("all 9 shield values exist") {
    for (int v = 1; v <= 9; ++v) {
      CHECK(reg.hasCard(CardType::Shield, v));
    }
  }
}

TEST_CASE("CardRegistry: getCard heals") {
  CardRegistry reg;
  reg.loadFromJson(readFile("assets/data/cards.json"));

  SUBCASE("minor-healing-potion value 1") {
    Card c = reg.getCard(CardType::Heal, 1);
    CHECK(c.slug == "minor-healing-potion");
    CHECK(c.value == 1);
  }

  SUBCASE("major-healing-potion value 7") {
    Card c = reg.getCard(CardType::Heal, 7);
    CHECK(c.slug == "major-healing-potion");
    CHECK(c.value == 7);
  }

  SUBCASE("holy-healing-potion value 9") {
    Card c = reg.getCard(CardType::Heal, 9);
    CHECK(c.slug == "holy-healing-potion");
    CHECK(c.value == 9);
  }

  SUBCASE("all 9 heal values exist") {
    for (int v = 1; v <= 9; ++v) {
      CHECK(reg.hasCard(CardType::Heal, v));
    }
  }
}

TEST_CASE("CardRegistry: getCard golds") {
  CardRegistry reg;
  reg.loadFromJson(readFile("assets/data/cards.json"));

  SUBCASE("one-coin value 1") {
    Card c = reg.getCard(CardType::Gold, 1);
    CHECK(c.slug == "one-coin");
    CHECK(c.value == 1);
  }

  SUBCASE("many-coins value 7") {
    Card c = reg.getCard(CardType::Gold, 7);
    CHECK(c.slug == "many-coins");
    CHECK(c.value == 7);
  }

  SUBCASE("lot-of-coins value 9") {
    Card c = reg.getCard(CardType::Gold, 9);
    CHECK(c.slug == "lot-of-coins");
    CHECK(c.value == 9);
  }

  SUBCASE("all 9 gold values exist") {
    for (int v = 1; v <= 9; ++v) {
      CHECK(reg.hasCard(CardType::Gold, v));
    }
  }
}

TEST_CASE("CardRegistry: getMonster") {
  CardRegistry reg;
  reg.loadFromJson(readFile("assets/data/cards.json"));

  SUBCASE("forest monster value 5") {
    Card c = reg.getMonster("forest", 5);
    CHECK(c.value == 5);
    CHECK(c.name == "Forest Monster 5");
    CHECK(c.spriteW == 168);
    CHECK(c.spriteH == 171);
    CHECK(c.visualSlug == "forest-5");
  }

  SUBCASE("abyss monster value 10") {
    Card c = reg.getMonster("abyss", 10);
    CHECK(c.value == 10);
    CHECK(c.name == "Abyss Monster 10");
  }

  SUBCASE("underworld monster value 14") {
    Card c = reg.getMonster("underworld", 14);
    CHECK(c.value == 14);
    CHECK(c.name == "Underworld Monster 14");
  }

  SUBCASE("nearest-value fallback keeps name and description for actual value") {
    Card c = reg.getMonster("underworld", 1);
    CHECK(c.value == 1);
    CHECK(c.name == "Underworld Monster 1");
    CHECK(c.description == "Deals 1 damage");
    CHECK(c.name != "Underworld Monster 5");
    CHECK(c.description != "Deals 5 damage");
    CHECK(c.spriteW > 0);
    CHECK(c.spriteH > 0);
    // Closest-art fallback keys the transform to the borrowed art (value 5).
    CHECK(c.visualSlug == "underworld-5");
  }

  SUBCASE("hasMonster checks") {
    CHECK(reg.hasMonster("forest", 5));
    CHECK_FALSE(reg.hasMonster("forest", 0));
    CHECK_FALSE(reg.hasMonster("nonexistent", 5));
  }
}

TEST_CASE("enrichBoard: unused slots remain untouched") {
  CardRegistry cards;
  cards.loadFromJson(readFile("assets/data/cards.json"));
  ItemRegistry items;
  items.loadFromJson(readFile("assets/data/items.json"));

  std::vector<std::vector<CardSlot>> board(1, std::vector<CardSlot>(3));
  enrichBoard(board, cards, items, std::string(Cards::Forest));

  for (const CardSlot& slot : board[0]) {
    CHECK(isEmptySlot(slot));
    CHECK(slot.card.name.empty());
    CHECK(slot.card.description.empty());
    CHECK(slot.card.spriteW == 0);
    CHECK(slot.card.spriteH == 0);
  }
}

TEST_CASE("enrichBoard: monsters get sprites from the active biome") {
  CardRegistry cards;
  cards.loadFromJson(readFile("assets/data/cards.json"));
  ItemRegistry items;
  items.loadFromJson(readFile("assets/data/items.json"));

  std::vector<std::vector<CardSlot>> board(2, std::vector<CardSlot>(3));
  board[0][0] = CardSlot{Card{"", CardType::Monster, 5, "", "", 0, 0, 0, 0}, false, false, true};
  board[0][1] = CardSlot{
    Card{std::string(Cards::Boss), CardType::Monster, 10, "", "", 0, 0, 0, 0}, false, false, true
  };

  enrichBoard(board, cards, items, std::string(Cards::Abyss));

  CHECK(board[0][0].card.spriteW > 0);
  CHECK(board[0][0].card.name == "Abyss Monster 5");
  CHECK(board[0][1].card.spriteW > 0);
  CHECK(board[0][1].card.name == "Abyss Monster 10");
}

TEST_CASE("enrichBoard: place/biome/end cards get their pinned 32x32 sprite rects (T041)") {
  CardRegistry cards;
  cards.loadFromJson(readFile("assets/data/cards.json"));
  ItemRegistry items;
  items.loadFromJson(readFile("assets/data/items.json"));

  std::vector<std::vector<CardSlot>> board(1, std::vector<CardSlot>(3));
  board[0][0] = CardSlot{
    Card{std::string(Cards::Chest), CardType::Place, 0, "", "", 0, 0, 0, 0}, false, false, true
  };
  board[0][1] = CardSlot{
    Card{std::string(Cards::Forest), CardType::Biome, 0, "", "", 0, 0, 0, 0}, false, false, true
  };
  board[0][2] = CardSlot{
    Card{std::string(Cards::End), CardType::EndCard, 0, "", "", 0, 0, 0, 0}, false, false, true
  };

  enrichBoard(board, cards, items, std::string(Cards::Forest));

  CHECK(board[0][0].card.spriteX == 1504);
  CHECK(board[0][0].card.spriteY == 554);
  CHECK(board[0][0].card.spriteW == 32);
  CHECK(board[0][1].card.spriteX == 1585);
  CHECK(board[0][1].card.spriteY == 519);
  CHECK(board[0][1].card.visualSlug == "forest");
  CHECK(board[0][2].card.spriteX == 1633);
  CHECK(board[0][2].card.spriteY == 471);
  CHECK(board[0][2].card.spriteW == 32);
}

TEST_CASE("enrichBoard: levels 4-6 monsters and boss get sprites from a fallback biome") {
  CardRegistry cards;
  cards.loadFromJson(readFile("assets/data/cards.json"));
  ItemRegistry items;
  items.loadFromJson(readFile("assets/data/items.json"));

  for (int level = 4; level <= 6; ++level) {
    std::mt19937 rng(42);
    LevelConfig config = logic::getLevelConfig(level);
    logic::GeneratedBoard result = logic::generateBoard(config, level, "", {}, false, rng);
    enrichBoard(result.slots, cards, items, result.biome);

    int monsterCount = 0;
    bool sawBoss = false;
    for (const auto& row : result.slots) {
      for (const CardSlot& slot : row) {
        if (!slot.placed || slot.card.cardType != CardType::Monster) {
          continue;
        }
        ++monsterCount;
        CHECK(slot.card.name != "");
        CHECK(slot.card.spriteW > 0);
        if (slot.card.slug == std::string(Cards::Boss)) {
          sawBoss = true;
        }
      }
    }
    CHECK(monsterCount > 0);
    CHECK(sawBoss);
    CHECK(!result.biome.empty());
  }
}

TEST_CASE("ItemRegistry: loadFromJson") {
  ItemRegistry reg;
  reg.loadFromJson(readFile("assets/data/items.json"));

  SUBCASE("apple") {
    CHECK(reg.hasItem("apple"));
    Card c = reg.getItem("apple");
    CHECK(c.name == "Apple");
    CHECK(c.description == "+10 HP on level change");
    CHECK(c.spriteW == 32);
  }

  SUBCASE("invisibility-cloak") {
    CHECK(reg.hasItem("invisibility-cloak"));
    Card c = reg.getItem("invisibility-cloak");
    CHECK(c.name == "Invisibility Cloak");
  }

  SUBCASE("monster-eye") {
    CHECK(reg.hasItem("monster-eye"));
    Card c = reg.getItem("monster-eye");
    CHECK(c.name == "Monster Eye");
  }

  SUBCASE("all 25 items loaded") {
    std::vector<std::string> expectedSlugs = {
      "apple",
      "dragon-wing",
      "monster-skull",
      "carrot",
      "fossil",
      "ring-of-vitality",
      "ring-of-protection",
      "ring-of-courage",
      "ring-of-greed",
      "cursed-shield",
      "ruby",
      "emerald",
      "amethyst",
      "monster-egg",
      "invisibility-cloak",
      "monster-eye",
      "map",
      "horn",
      "scales",
      "omelette",
      "athelas",
      "raw-meat",
      "rotten-meat",
      "rusty-shield",
      "shiny-shield"
    };
    int count = 0;
    for (const auto& slug : expectedSlugs) {
      if (reg.hasItem(slug)) {
        ++count;
      }
    }
    CHECK(count == 25);
  }
}

TEST_CASE("HeroRegistry: loadFromJson") {
  HeroRegistry reg;
  reg.loadFromJson(readFile("assets/data/heroes.json"));

  SUBCASE("headless-knight") {
    CHECK(reg.hasHero("headless-knight"));
    HeroData h = reg.getHero("headless-knight");
    CHECK(h.name == "Headless Knight");
    CHECK(h.lifeMax == 15);
    CHECK(h.shield == 0);
    CHECK(h.cost == 0);
    CHECK_FALSE(h.locked);
    CHECK(h.startingItems.size() == 2);
    CHECK(h.startingItems[0] == "map");
    CHECK(h.startingItems[1] == "apple");
    // T041: full sprite rect retained for the web hero illustration.
    CHECK(h.spriteX == 1216);
    CHECK(h.spriteY == 828);
    CHECK(h.spriteW == 111);
    CHECK(h.spriteH == 180);
  }

  SUBCASE("warrior") {
    HeroData h = reg.getHero("warrior");
    CHECK(h.name == "Warrior");
    CHECK(h.shield == 10);
    CHECK(h.startingItems.size() == 2);
    CHECK(h.startingItems[0] == "shiny-shield");
    CHECK(h.startingItems[1] == "emerald");
    CHECK_FALSE(h.locked);
  }

  SUBCASE("thief") {
    HeroData h = reg.getHero("thief");
    CHECK(h.cost == 50);
    CHECK(h.startingItems.size() == 2);
    CHECK(h.startingItems[0] == "invisibility-cloak");
    CHECK(h.startingItems[1] == "monster-eye");
  }

  SUBCASE("custom heroes are locked") {
    CHECK(reg.getHero("dark-knight").locked);
    CHECK(reg.getHero("mage").locked);
    CHECK(reg.getHero("spirit").locked);
    CHECK(reg.getHero("anubis").locked);
  }

  SUBCASE("allHeroes returns 8") {
    auto heroes = reg.allHeroes();
    CHECK(heroes.size() == 8);
  }
}

TEST_CASE("LevelRegistry: loadFromJson") {
  LevelRegistry reg;
  reg.loadFromJson(readFile("assets/data/levels.json"));

  SUBCASE("level 1") {
    LevelData l = reg.getLevel(1);
    CHECK(l.rows == 15);
    CHECK(l.monsterRate == 100);
    CHECK(l.healRate == 33);
    CHECK(l.itemRate == 1);
  }

  SUBCASE("level 4 monster_values (T039 array ruling)") {
    LevelData l = reg.getLevel(4);
    CHECK(l.monsterValues.size() == 8);
    CHECK(l.monsterValues[0] == 9);
    CHECK(l.monsterValues[7] == 11);
  }

  SUBCASE("level 6 monster_values (T039 array ruling)") {
    LevelData l = reg.getLevel(6);
    CHECK(l.monsterValues.size() == 9);
    CHECK(l.monsterValues.front() == 5);
    CHECK(l.monsterValues.back() == 13);
  }

  SUBCASE("registry LevelConfig matches compiled getLevelConfig for all levels") {
    for (int level = 1; level <= 6; ++level) {
      LevelConfig fromRegistry = reg.toLevelConfig(level);
      LevelConfig compiled = logic::getLevelConfig(level);
      CHECK(fromRegistry.rows == compiled.rows);
      CHECK(fromRegistry.cardsPerRow == compiled.cardsPerRow);
      CHECK(fromRegistry.monsterRate == compiled.monsterRate);
      CHECK(fromRegistry.shieldRate == compiled.shieldRate);
      CHECK(fromRegistry.healRate == compiled.healRate);
      CHECK(fromRegistry.goldRate == compiled.goldRate);
      CHECK(fromRegistry.itemRate == compiled.itemRate);
      CHECK(fromRegistry.monsterValues == compiled.monsterValues);
    }
  }
}

TEST_CASE("BiomeRegistry: loadFromJson") {
  BiomeRegistry reg;
  reg.loadFromJson(readFile("assets/data/biomes.json"));

  SUBCASE("forest level 1") {
    BiomeData b = reg.getBiome("forest");
    CHECK(b.name == "Forest");
    CHECK(b.level == 1);
  }

  SUBCASE("abyss level 2") {
    BiomeData b = reg.getBiome("abyss");
    CHECK(b.level == 2);
  }

  SUBCASE("underworld level 3") {
    BiomeData b = reg.getBiome("underworld");
    CHECK(b.level == 3);
  }

  SUBCASE("getBiomesForLevel") {
    auto level1 = reg.getBiomesForLevel(1);
    CHECK(level1.size() == 4);
    auto level2 = reg.getBiomesForLevel(2);
    CHECK(level2.size() == 1);
    CHECK(level2[0] == "abyss");
  }
}

TEST_CASE("loadAllRegistries") {
  AllRegistries regs = loadAllRegistries();
  CHECK(regs.cards.hasCard(CardType::Shield, 7));
  CHECK(regs.items.hasItem("apple"));
  CHECK(regs.heroes.hasHero("warrior"));
}

TEST_CASE("CardRegistry: missing JSON returns defaults") {
  CardRegistry reg;
  reg.loadFromJson("");
  Card c = reg.getCard(CardType::Shield, 5);
  CHECK(c.value == 5);
  CHECK(c.slug.empty());
}

TEST_CASE("HeroRegistry: missing JSON returns defaults") {
  HeroRegistry reg;
  reg.loadFromJson("");
  HeroData h = reg.getHero("warrior");
  CHECK(h.slug == "warrior");
  CHECK(h.name == "warrior");
  CHECK(h.locked == true);
}
