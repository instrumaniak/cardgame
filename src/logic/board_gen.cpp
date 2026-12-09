// src/logic/board_gen.cpp — Board generation implementation
#include "logic/board_gen.h"

#include "core/slugs.h"
#include "logic/items.h"

#include <algorithm>

namespace game::logic {

// Create a minimal card with type and value
static Card makeCard(CardType type, int value, std::string_view slug = "") {
  return Card{std::string(slug), type, value, "", "", 0, 0, 0, 0};
}

// A slot filled with a real card.
static CardSlot placedSlot(Card card) {
  return CardSlot{std::move(card), false, false, true};
}

// Pick a random card type based on level rates (excluding monsters for first row)
static CardType
pickCardType(const LevelConfig& config, std::mt19937& rng, bool excludeMonsters = false) {
  std::vector<std::pair<CardType, int>> rates = {
    {CardType::Shield, config.shieldRate},
    {CardType::Heal, config.healRate},
    {CardType::Gold, config.goldRate},
    {CardType::Item, config.itemRate},
  };
  if (!excludeMonsters) {
    rates.insert(rates.begin(), {CardType::Monster, config.monsterRate});
  }
  return weightedPick<CardType>(rates, rng);
}

// Pick a random value for a card type
static int pickCardValue(CardType type, const LevelConfig& config, std::mt19937& rng) {
  if (type == CardType::Monster) {
    if (config.monsterValues.empty()) {
      return 0;
    }
    std::uniform_int_distribution<int> dist(0, static_cast<int>(config.monsterValues.size()) - 1);
    return config.monsterValues[dist(rng)];
  }
  // Shield, Heal, Gold: random 1-9
  std::uniform_int_distribution<int> dist(1, 9);
  return dist(rng);
}

GeneratedBoard generateBoard(
  const LevelConfig& config,
  int level,
  const std::vector<std::string>& availableBiomes,
  std::mt19937& rng
) {
  int totalRows = config.rows;

  // Later levels re-use the current biome. Levels 1-3 supply it explicitly;
  // levels 4+ and chests fall back to the deepest matching biome so monsters
  // can still find sprite data.
  const std::string monsterBiome = availableBiomes.empty()
                                     ? std::string(level >= 3 ? Cards::Underworld : Cards::Abyss)
                                     : availableBiomes[0];

  // Step 0: Create empty board (rows x 3)
  std::vector<std::vector<CardSlot>> board(totalRows, std::vector<CardSlot>(3));

  // Step 1: Place chests in rows 0..totalRows-4 (avoids last 3 rows)
  int chestCount = 1 + (level - 1) / 2;
  for (int i = 0; i < chestCount; ++i) {
    int chestRowMax = std::max(0, totalRows - 4);
    std::uniform_int_distribution<int> rowDist(0, chestRowMax);
    std::uniform_int_distribution<int> slotDist(0, 2);
    int row = rowDist(rng);
    int slot = slotDist(rng);
    std::string slug = weightedPick<std::string>(
      {{std::string(Cards::Chest), 80}, {std::string(Cards::GoldenChest), 20}}, rng
    );
    board[row][slot] = placedSlot(makeCard(CardType::Place, 0, slug));
  }

  // Step 2: Place items in rows 0..totalRows-3 (avoids last 2 rows)
  int itemCount = 1 + (level - 1) / 2;
  for (int i = 0; i < itemCount; ++i) {
    int itemRowMax = std::max(0, totalRows - 3);
    std::uniform_int_distribution<int> rowDist(0, itemRowMax);
    std::uniform_int_distribution<int> slotDist(0, 2);
    int row = rowDist(rng);
    int slot = slotDist(rng);
    board[row][slot] = placedSlot(makeCard(CardType::Item, 0, Cards::Item));
  }

  // Step 3: Fill first row (row 0) — no monsters
  for (int col = 0; col < 3; ++col) {
    CardType ct = board[0][col].card.cardType;
    if (ct == CardType::Place || ct == CardType::Item) {
      continue; // already placed by chest/item step
    }
    CardType type = pickCardType(config, rng, true);
    int value = pickCardValue(type, config, rng);
    board[0][col] = placedSlot(makeCard(type, value));
  }

  // Step 4: Fill last row — biome cards or end card on level 6
  GeneratedBoard result;
  result.hasEndCard = (level == 6);

  if (level == 6) {
    board[totalRows - 1][1] = placedSlot(makeCard(CardType::EndCard, 0, Cards::End));
    result.biome = monsterBiome;
  } else {
    result.biome = monsterBiome;
    int biomeCount = std::min(static_cast<int>(availableBiomes.size()), 3);
    if (biomeCount == 0) {
      // No biomes available — leave last row empty
    } else if (biomeCount == 1) {
      board[totalRows - 1][1] = placedSlot(makeCard(CardType::Biome, 0, availableBiomes[0]));
    } else if (biomeCount == 2) {
      board[totalRows - 1][0] = placedSlot(makeCard(CardType::Biome, 0, availableBiomes[0]));
      board[totalRows - 1][2] = placedSlot(makeCard(CardType::Biome, 0, availableBiomes[1]));
    } else {
      board[totalRows - 1][0] = placedSlot(makeCard(CardType::Biome, 0, availableBiomes[0]));
      board[totalRows - 1][1] = placedSlot(makeCard(CardType::Biome, 0, availableBiomes[1]));
      board[totalRows - 1][2] = placedSlot(makeCard(CardType::Biome, 0, availableBiomes[2]));
    }
  }

  // Step 5: Second-to-last row — BOSS monster in center slot
  int bossRow = totalRows - 2;
  if (!config.monsterValues.empty()) {
    int bossValue = config.monsterValues.back();
    board[bossRow][1] = placedSlot(makeCard(CardType::Monster, bossValue, Cards::Boss));
  }

  // Step 6: Fill remaining normal rows with weighted random
  // Rows 1 to totalRows-3 (inclusive), skipping already-filled slots
  for (int row = 1; row <= totalRows - 3; ++row) {
    // Determine number of cards: 1, 2, or 3
    std::vector<std::pair<int, int>> cardCountRates = {
      {1, config.cardsPerRow[0]},
      {2, config.cardsPerRow[1]},
      {3, config.cardsPerRow[2]},
    };
    int cardCount = weightedPick<int>(cardCountRates, rng);

    // Pick positions for cards (only empty/default slots)
    std::vector<int> emptySlots;
    for (int col = 0; col < 3; ++col) {
      auto ct = board[row][col].card.cardType;
      if (ct == CardType::Place || ct == CardType::Item) {
        continue; // don't overwrite chests/items
      }
      if (board[row][col].card.slug == Cards::Boss) {
        continue; // don't overwrite boss
      }
      emptySlots.push_back(col);
    }

    // Shuffle and pick up to cardCount positions
    std::shuffle(emptySlots.begin(), emptySlots.end(), rng);
    int toPlace = std::min(cardCount, static_cast<int>(emptySlots.size()));

    for (int i = 0; i < toPlace; ++i) {
      int col = emptySlots[i];
      CardType type = pickCardType(config, rng);
      int value = pickCardValue(type, config, rng);
      board[row][col] =
        placedSlot(makeCard(type, value, type == CardType::Monster ? monsterBiome : ""));
    }
  }

  result.slots = std::move(board);
  return result;
}

Card spawnLoot(const LevelConfig& config, const std::vector<Card>& items, std::mt19937& rng) {
  int healRate = config.healRate;
  int shieldRate = config.shieldRate;
  int monsterRate = config.monsterRate;

  if (hasItem(items, Cards::Horn)) {
    healRate += 20;
  }
  if (hasItem(items, Cards::Scales)) {
    shieldRate += 20;
  }
  if (hasItem(items, Cards::Fossil)) {
    monsterRate += 10;
  }

  std::vector<std::pair<CardType, int>> rates = {
    {CardType::Monster, monsterRate},
    {CardType::Shield, shieldRate},
    {CardType::Heal, healRate},
    {CardType::Gold, config.goldRate},
  };

  CardType type = weightedPick<CardType>(rates, rng);
  int value = pickCardValue(type, config, rng);
  return makeCard(type, value);
}

} // namespace game::logic
