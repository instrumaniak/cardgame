// src/logic/test_level_config.cpp — Unit tests for level configuration
#include "core/slugs.h"
#include "doctest/doctest.h"
#include "logic/level_config.h"

#include <algorithm>

using namespace game;
using namespace game::logic;

using game::Cards::Abyss;
using game::Cards::Cave;
using game::Cards::Desert;
using game::Cards::EnchantedLands;
using game::Cards::Forest;
using game::Cards::Underworld;

TEST_CASE("getLevelConfig returns correct configs for all 6 levels") {
  SUBCASE("Level 1") {
    LevelConfig cfg = getLevelConfig(1);
    CHECK(cfg.rows == 15);
    CHECK(cfg.monsterRate == 100);
    CHECK(cfg.shieldRate == 33);
    CHECK(cfg.healRate == 33);
    CHECK(cfg.goldRate == 33);
    CHECK(cfg.itemRate == 1);
    CHECK(cfg.cardsPerRow[0] == 10);
    CHECK(cfg.cardsPerRow[1] == 15);
    CHECK(cfg.cardsPerRow[2] == 75);
    CHECK(cfg.monsterValues == std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8, 9});
  }

  SUBCASE("Level 2") {
    LevelConfig cfg = getLevelConfig(2);
    CHECK(cfg.rows == 15);
    CHECK(cfg.monsterRate == 107);
    CHECK(cfg.shieldRate == 31);
    CHECK(cfg.healRate == 31);
    CHECK(cfg.goldRate == 31);
    CHECK(cfg.itemRate == 1);
    CHECK(cfg.cardsPerRow[0] == 10);
    CHECK(cfg.cardsPerRow[1] == 15);
    CHECK(cfg.cardsPerRow[2] == 75);
    CHECK(cfg.monsterValues == std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8, 9});
  }

  SUBCASE("Level 3") {
    LevelConfig cfg = getLevelConfig(3);
    CHECK(cfg.rows == 15);
    CHECK(cfg.monsterRate == 113);
    CHECK(cfg.shieldRate == 29);
    CHECK(cfg.healRate == 29);
    CHECK(cfg.goldRate == 29);
    CHECK(cfg.itemRate == 1);
    CHECK(cfg.cardsPerRow[0] == 15);
    CHECK(cfg.cardsPerRow[1] == 20);
    CHECK(cfg.cardsPerRow[2] == 65);
    CHECK(cfg.monsterValues == std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8, 9});
  }

  SUBCASE("Level 4 — weighted monster values") {
    LevelConfig cfg = getLevelConfig(4);
    CHECK(cfg.rows == 15);
    CHECK(cfg.monsterRate == 113);
    CHECK(cfg.shieldRate == 29);
    CHECK(cfg.healRate == 29);
    CHECK(cfg.goldRate == 29);
    CHECK(cfg.itemRate == 1);
    CHECK(cfg.cardsPerRow[0] == 15);
    CHECK(cfg.cardsPerRow[1] == 20);
    CHECK(cfg.cardsPerRow[2] == 65);
    CHECK(cfg.monsterValues == std::vector<int>{9, 9, 9, 10, 10, 11, 11, 11});
  }

  SUBCASE("Level 5") {
    LevelConfig cfg = getLevelConfig(5);
    CHECK(cfg.rows == 15);
    CHECK(cfg.monsterRate == 100);
    CHECK(cfg.shieldRate == 33);
    CHECK(cfg.healRate == 33);
    CHECK(cfg.goldRate == 33);
    CHECK(cfg.itemRate == 1);
    CHECK(cfg.cardsPerRow[0] == 15);
    CHECK(cfg.cardsPerRow[1] == 20);
    CHECK(cfg.cardsPerRow[2] == 65);
    CHECK(cfg.monsterValues == std::vector<int>{3, 4, 5, 6, 7, 8, 9, 10, 11, 12});
  }

  SUBCASE("Level 6") {
    LevelConfig cfg = getLevelConfig(6);
    CHECK(cfg.rows == 15);
    CHECK(cfg.monsterRate == 107);
    CHECK(cfg.shieldRate == 31);
    CHECK(cfg.healRate == 31);
    CHECK(cfg.goldRate == 31);
    CHECK(cfg.itemRate == 1);
    CHECK(cfg.cardsPerRow[0] == 25);
    CHECK(cfg.cardsPerRow[1] == 25);
    CHECK(cfg.cardsPerRow[2] == 50);
    CHECK(cfg.monsterValues == std::vector<int>{5, 6, 7, 8, 9, 10, 11, 12, 13});
  }
}

TEST_CASE("getLevelConfig clamps out-of-range levels") {
  SUBCASE("Level 0 clamps to level 1") {
    LevelConfig cfg = getLevelConfig(0);
    CHECK(cfg.monsterRate == 100);
  }
  SUBCASE("Level 7 clamps to level 6") {
    LevelConfig cfg = getLevelConfig(7);
    CHECK(cfg.cardsPerRow[0] == 25);
  }
}

TEST_CASE("getChestConfig — regular chest") {
  LevelConfig cfg = getChestConfig(Cards::Chest, 1);
  CHECK(cfg.rows == 2);
  CHECK(cfg.itemRate == 70);
  CHECK(cfg.shieldRate == 10);
  CHECK(cfg.healRate == 10);
  CHECK(cfg.goldRate == 10);
  CHECK(cfg.monsterRate == 0);
  CHECK(cfg.cardsPerRow[0] == 5);
  CHECK(cfg.cardsPerRow[1] == 10);
  CHECK(cfg.cardsPerRow[2] == 85);
}

TEST_CASE("getChestConfig — golden chest") {
  LevelConfig cfg = getChestConfig(Cards::GoldenChest, 1);
  CHECK(cfg.rows == 3);
  CHECK(cfg.itemRate == 55);
  CHECK(cfg.shieldRate == 15);
  CHECK(cfg.healRate == 15);
  CHECK(cfg.goldRate == 15);
  CHECK(cfg.monsterRate == 0);
  // Web golden_chest data: 10/15/75 (T043 correction).
  CHECK(cfg.cardsPerRow[0] == 10);
  CHECK(cfg.cardsPerRow[1] == 15);
  CHECK(cfg.cardsPerRow[2] == 75);
}

TEST_CASE("getChestConfig — level 5 wider rows") {
  SUBCASE("Regular chest at level 5") {
    LevelConfig cfg = getChestConfig(Cards::Chest, 5);
    CHECK(cfg.cardsPerRow[0] == 20);
    CHECK(cfg.cardsPerRow[1] == 30);
    CHECK(cfg.cardsPerRow[2] == 50);
  }
  SUBCASE("Golden chest at level 5") {
    LevelConfig cfg = getChestConfig(Cards::GoldenChest, 5);
    CHECK(cfg.cardsPerRow[0] == 20);
    CHECK(cfg.cardsPerRow[1] == 30);
    CHECK(cfg.cardsPerRow[2] == 50);
  }
}

TEST_CASE("biomeGroup") {
  SUBCASE("groups by data-file level") {
    auto group1 = biomeGroup(1);
    CHECK(group1.size() == 4);
    CHECK(group1[0] == Cards::Forest);
    CHECK(group1[1] == Cards::Cave);
    CHECK(group1[2] == Cards::EnchantedLands);
    CHECK(group1[3] == Cards::Desert);
    auto group2 = biomeGroup(2);
    CHECK(group2.size() == 1);
    CHECK(group2[0] == Cards::Abyss);
    auto group3 = biomeGroup(3);
    CHECK(group3.size() == 1);
    CHECK(group3[0] == Cards::Underworld);
  }
  SUBCASE("out-of-range group is empty") {
    CHECK(biomeGroup(0).empty());
    CHECK(biomeGroup(4).empty());
  }
}

TEST_CASE("nextLevelBiomeChoices drains groups in order (T043)") {
  std::mt19937 rng(42);
  auto contains = [](const std::vector<std::string>& v, std::string_view slug) {
    return std::find(v.begin(), v.end(), std::string(slug)) != v.end();
  };

  SUBCASE("nothing visited offers all group-1 biomes") {
    auto choices = nextLevelBiomeChoices({}, rng);
    CHECK(choices.size() == 4);
    CHECK(contains(choices, Forest));
    CHECK_FALSE(contains(choices, Abyss));
  }

  SUBCASE("remaining group-1 biomes offered before group 2") {
    auto choices = nextLevelBiomeChoices({std::string(Forest)}, rng);
    CHECK(choices.size() == 3);
    CHECK_FALSE(contains(choices, Forest));
    CHECK_FALSE(contains(choices, Abyss));
  }

  SUBCASE("group 1 drained offers abyss, then underworld, then nothing") {
    std::vector<std::string> visited = {
      std::string(Forest), std::string(Cave), std::string(EnchantedLands), std::string(Desert)
    };
    auto choices = nextLevelBiomeChoices(visited, rng);
    CHECK(choices.size() == 1);
    CHECK(choices[0] == Cards::Abyss);

    visited.push_back(std::string(Abyss));
    choices = nextLevelBiomeChoices(visited, rng);
    CHECK(choices.size() == 1);
    CHECK(choices[0] == Cards::Underworld);

    visited.push_back(std::string(Underworld));
    CHECK(nextLevelBiomeChoices(visited, rng).empty());
  }
}

TEST_CASE("ensureInitialBiome samples a group-1 biome once (T043)") {
  std::mt19937 rng(42);
  GameState state{};
  state.inChest = false;
  std::string picked = ensureInitialBiome(state, rng);
  CHECK_FALSE(picked.empty());
  CHECK(state.currentBiome == picked);
  CHECK(state.visitedBiomes.size() == 1);
  CHECK(state.visitedBiomes[0] == picked);

  // Second call is a no-op (already set).
  CHECK(ensureInitialBiome(state, rng) == picked);
  CHECK(state.visitedBiomes.size() == 1);
}
