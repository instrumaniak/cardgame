// src/logic/test_board_gen.cpp — Unit tests for board generation
#include "core/slugs.h"
#include "doctest/doctest.h"
#include "logic/board_gen.h"

#include <cstdlib>
#include <map>
#include <set>

using namespace game;
using namespace game::logic;

using game::Cards::Abyss;
using game::Cards::Cave;
using game::Cards::Desert;
using game::Cards::EnchantedLands;
using game::Cards::Forest;
using game::Cards::Underworld;

TEST_CASE("weightedPick returns values proportional to rates") {
  std::mt19937 rng(42);
  std::map<std::string, int> counts;
  int trials = 10000;

  for (int i = 0; i < trials; ++i) {
    std::string val = weightedPick<std::string>({{"a", 70}, {"b", 20}, {"c", 10}}, rng);
    counts[val]++;
  }

  CHECK(counts["a"] > 6000);
  CHECK(counts["b"] > 1500);
  CHECK(counts["b"] < 2500);
  CHECK(counts["c"] > 500);
  CHECK(counts["c"] < 1500);
}

TEST_CASE("generateBoard — correct dimensions") {
  std::mt19937 rng(42);
  LevelConfig cfg = getLevelConfig(1);
  auto board = generateBoard(
    cfg, 1, std::string(Forest), {std::string(Cave), std::string(Desert)}, false, rng
  );

  CHECK(board.slots.size() == 15);
  for (const auto& row : board.slots) {
    CHECK(row.size() == 3);
  }
}

TEST_CASE("generateBoard — first row has no monsters") {
  std::mt19937 rng(42);
  LevelConfig cfg = getLevelConfig(1);
  auto board = generateBoard(
    cfg, 1, std::string(Forest), {std::string(Cave), std::string(Desert)}, false, rng
  );

  for (int col = 0; col < 3; ++col) {
    CHECK(board.slots[0][col].card.cardType != CardType::Monster);
  }
}

TEST_CASE("generateBoard — last row has biome or end card") {
  SUBCASE("Level 1 — biome cards") {
    std::mt19937 rng(42);
    LevelConfig cfg = getLevelConfig(1);
    auto board = generateBoard(
      cfg, 1, std::string(Forest), {std::string(Cave), std::string(Desert)}, false, rng
    );

    int biomeCount = 0;
    for (int col = 0; col < 3; ++col) {
      if (board.slots[14][col].card.cardType == CardType::Biome) {
        biomeCount++;
      }
    }
    CHECK(biomeCount >= 1);
    CHECK(!board.hasEndCard);
  }

  SUBCASE("Level 6 — end card") {
    std::mt19937 rng(42);
    LevelConfig cfg = getLevelConfig(6);
    auto board = generateBoard(cfg, 6, std::string(Underworld), {}, false, rng);

    bool hasEnd = false;
    for (int col = 0; col < 3; ++col) {
      if (board.slots[14][col].card.cardType == CardType::EndCard) {
        hasEnd = true;
      }
    }
    CHECK(hasEnd);
    CHECK(board.hasEndCard);
  }
}

TEST_CASE("generateBoard — placed slots are never confused with unused slots") {
  for (int level = 1; level <= 6; ++level) {
    std::mt19937 rng(42);
    LevelConfig cfg = getLevelConfig(level);
    auto board = generateBoard(cfg, level, "", {}, false, rng);

    int placedCount = 0;
    for (const auto& row : board.slots) {
      for (const auto& slot : row) {
        if (slot.placed) {
          ++placedCount;
          CHECK(!isEmptySlot(slot));
        } else {
          CHECK(isEmptySlot(slot));
        }
      }
    }
    CHECK(placedCount > 0);
  }
}

TEST_CASE("generateBoard — boss in second-to-last row center") {
  std::mt19937 rng(42);
  LevelConfig cfg = getLevelConfig(1);
  auto board = generateBoard(
    cfg, 1, std::string(Forest), {std::string(Cave), std::string(Desert)}, false, rng
  );

  CHECK(board.slots[13][1].card.cardType == CardType::Monster);
  CHECK(board.slots[13][1].card.value == 9); // max of level 1 monsterValues
}

TEST_CASE("generateBoard — chest placement in valid rows") {
  std::mt19937 rng(42);
  LevelConfig cfg = getLevelConfig(2);
  auto board = generateBoard(cfg, 2, std::string(Abyss), {std::string(Underworld)}, false, rng);

  for (int row = 0; row < 15; ++row) {
    for (int col = 0; col < 3; ++col) {
      if (board.slots[row][col].card.cardType == CardType::Place) {
        CHECK(row <= 12); // rows 0..12 (web _.random(0, r-3) inclusive)
      }
    }
  }
}

TEST_CASE("generateBoard — no monster in first row across many seeds") {
  for (int seed = 0; seed < 100; ++seed) {
    std::mt19937 rng(seed);
    LevelConfig cfg = getLevelConfig(1);
    auto board = generateBoard(
      cfg, 1, std::string(Forest), {std::string(Cave), std::string(Desert)}, false, rng
    );

    for (int col = 0; col < 3; ++col) {
      CHECK(board.slots[0][col].card.cardType != CardType::Monster);
    }
  }
}

TEST_CASE("generateBoard — last row biome/end across many seeds") {
  for (int seed = 0; seed < 100; ++seed) {
    std::mt19937 rng(seed);

    SUBCASE("Level 1") {
      LevelConfig cfg = getLevelConfig(1);
      auto board = generateBoard(
        cfg, 1, std::string(Forest), {std::string(Cave), std::string(Desert)}, false, rng
      );
      bool hasSpecial = false;
      for (int col = 0; col < 3; ++col) {
        auto type = board.slots[14][col].card.cardType;
        if (type == CardType::Biome || type == CardType::EndCard) {
          hasSpecial = true;
        }
      }
      CHECK(hasSpecial);
    }

    SUBCASE("Level 6") {
      LevelConfig cfg = getLevelConfig(6);
      auto board = generateBoard(cfg, 6, std::string(Underworld), {}, false, rng);
      bool hasEnd = false;
      for (int col = 0; col < 3; ++col) {
        if (board.slots[14][col].card.cardType == CardType::EndCard) {
          hasEnd = true;
        }
      }
      CHECK(hasEnd);
    }
  }
}

TEST_CASE("generateBoard — boss always in center of second-to-last row") {
  for (int seed = 0; seed < 100; ++seed) {
    std::mt19937 rng(seed);
    LevelConfig cfg = getLevelConfig(3);
    auto board = generateBoard(cfg, 3, std::string(Underworld), {}, false, rng);

    CHECK(board.slots[13][1].card.cardType == CardType::Monster);
    CHECK(board.slots[13][1].card.value >= 1);
  }
}

TEST_CASE("generateBoard — every row reachable from any hero column (T043)") {
  // The web sparse-row patterns guarantee a placed card within drop range
  // (|col - heroCol| <= 1) of every column in the previous row.
  auto rowReachableFromAnywhere = [](const std::vector<CardSlot>& row) {
    for (int from = 0; from < 3; ++from) {
      bool any = false;
      for (int col = 0; col < 3; ++col) {
        if (row[col].placed && std::abs(col - from) <= 1) {
          any = true;
        }
      }
      if (!any) {
        return false;
      }
    }
    return true;
  };

  for (int level = 1; level <= 6; ++level) {
    for (int seed = 0; seed < 50; ++seed) {
      std::mt19937 rng(seed * 31 + level);
      LevelConfig cfg = getLevelConfig(level);
      auto board = generateBoard(
        cfg, level, std::string(Forest), {std::string(Cave), std::string(Desert)}, false, rng
      );
      for (const auto& row : board.slots) {
        CHECK(rowReachableFromAnywhere(row));
      }
    }
  }

  SUBCASE("chest boards are reachable too") {
    for (std::string_view chestType : {Cards::Chest, Cards::GoldenChest}) {
      std::mt19937 rng(7);
      LevelConfig cfg = getChestConfig(chestType, 1);
      auto board = generateBoard(cfg, 1, std::string(Forest), {}, true, rng);
      for (const auto& row : board.slots) {
        CHECK(rowReachableFromAnywhere(row));
      }
    }
  }
}

TEST_CASE("generateBoard — single-card sparse rows are centre only (T043)") {
  for (int seed = 0; seed < 100; ++seed) {
    std::mt19937 rng(seed);
    LevelConfig cfg = getLevelConfig(6); // highest 1-card rate (25%)
    auto board = generateBoard(cfg, 6, std::string(Underworld), {}, false, rng);
    for (int row = 1; row <= 12; ++row) {
      int placed = 0;
      int placedCol = -1;
      for (int col = 0; col < 3; ++col) {
        if (board.slots[row][col].placed) {
          ++placed;
          placedCol = col;
        }
      }
      if (placed == 1) {
        CHECK(placedCol == 1);
      }
    }
  }
}

TEST_CASE("generateBoard — chest mode: back card centre, no boss/place (T043)") {
  std::mt19937 rng(42);
  LevelConfig cfg = getChestConfig(Cards::GoldenChest, 1);
  auto board = generateBoard(cfg, 1, std::string(Desert), {}, true, rng);

  CHECK(board.slots.size() == 3);
  CHECK(board.slots[2][1].placed);
  CHECK(board.slots[2][1].card.cardType == CardType::Biome);
  CHECK(board.slots[2][1].card.slug == std::string(Desert));
  CHECK_FALSE(board.slots[2][0].placed);
  CHECK_FALSE(board.slots[2][2].placed);
  for (const auto& row : board.slots) {
    for (const auto& slot : row) {
      if (slot.placed) {
        CHECK(slot.card.cardType != CardType::Place);
        CHECK(slot.card.slug != std::string(Cards::Boss));
      }
    }
  }
}

TEST_CASE("generateBoard — last-row biome placement by choice count (T043)") {
  SUBCASE("one choice lands centre") {
    std::mt19937 rng(42);
    LevelConfig cfg = getLevelConfig(2);
    auto board = generateBoard(cfg, 2, std::string(Abyss), {std::string(Abyss)}, false, rng);
    CHECK(board.slots[14][1].card.cardType == CardType::Biome);
    CHECK_FALSE(board.slots[14][0].placed);
    CHECK_FALSE(board.slots[14][2].placed);
  }
  SUBCASE("two choices land on the edges") {
    std::mt19937 rng(42);
    LevelConfig cfg = getLevelConfig(1);
    auto board = generateBoard(
      cfg, 1, std::string(Forest), {std::string(Cave), std::string(Desert)}, false, rng
    );
    CHECK(board.slots[14][0].card.cardType == CardType::Biome);
    CHECK(board.slots[14][2].card.cardType == CardType::Biome);
    CHECK_FALSE(board.slots[14][1].placed);
  }
  SUBCASE("three choices fill the row") {
    std::mt19937 rng(42);
    LevelConfig cfg = getLevelConfig(1);
    auto board = generateBoard(
      cfg,
      1,
      std::string(Forest),
      {std::string(Cave), std::string(Desert), std::string(EnchantedLands)},
      false,
      rng
    );
    for (int col = 0; col < 3; ++col) {
      CHECK(board.slots[14][col].card.cardType == CardType::Biome);
    }
  }
}
