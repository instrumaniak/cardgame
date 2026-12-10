// src/logic/board_gen.cpp — Board generation implementation
#include "logic/board_gen.h"

#include "core/slugs.h"
#include "logic/items.h"

#include <algorithm>

namespace game::logic {

// Create a minimal card with type and value
static Card makeCard(CardType type, int value, std::string_view slug = "") {
  return Card{std::string(slug), type, value, "", "", 0, 0, 0, 0, ""};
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
    uint32_t idx = boundedBelow(rng, static_cast<uint32_t>(config.monsterValues.size()));
    return config.monsterValues[idx];
  }
  // Shield, Heal, Gold (and Item, whose printed value is unused): random 1-9
  return boundedRange(rng, 1, 9);
}

GeneratedBoard generateBoard(
  const LevelConfig& config,
  int level,
  const std::string& biomeSlug,
  const std::vector<std::string>& exitBiomeChoices,
  bool inChest,
  std::mt19937& rng
) {
  int totalRows = config.rows;
  if (totalRows <= 0) {
    return GeneratedBoard{};
  }

  // Monster art biome: the run's current biome (T043). Empty slug (direct
  // test/scenario calls) falls back to the deepest groups by level.
  const std::string monsterBiome =
    biomeSlug.empty() ? std::string(level >= 3 ? Cards::Underworld : Cards::Abyss) : biomeSlug;

  // Step 0: Create empty board (rows x 3)
  std::vector<std::vector<CardSlot>> board(totalRows, std::vector<CardSlot>(3));

  if (!inChest) {
    // Step 1: Place the chest (web nb_places = 1 at every main level) in
    // rows 0..totalRows-3 (web _.random(0, r-3), inclusive).
    {
      int row = boundedRange(rng, 0, std::max(0, totalRows - 3));
      int slot = boundedRange(rng, 0, 2);
      std::string slug = weightedPick<std::string>(
        {{std::string(Cards::Chest), 80}, {std::string(Cards::GoldenChest), 20}}, rng
      );
      board[row][slot] = placedSlot(makeCard(CardType::Place, 0, slug));
    }

    // Step 2: Place the pre-seeded item card (web nb_items = 1), same rows.
    {
      int row = boundedRange(rng, 0, std::max(0, totalRows - 3));
      int slot = boundedRange(rng, 0, 2);
      board[row][slot] = placedSlot(makeCard(CardType::Item, 0, Cards::Item));
    }
  }

  // Step 3: Fill first row (row 0) — no monsters. Pre-seeded place/item
  // slots (main board only) keep their cards.
  for (int col = 0; col < 3; ++col) {
    if (board[0][col].placed) {
      continue;
    }
    CardType type = pickCardType(config, rng, true);
    int value = pickCardValue(type, config, rng);
    board[0][col] = placedSlot(makeCard(type, value));
  }

  // Step 4: Fill last row.
  GeneratedBoard result;
  result.biome = monsterBiome;
  if (inChest) {
    // Chest exit: back-to-current-biome card in the centre (web
    // back_sentence card, no-hover; port renders it like a biome card).
    board[totalRows - 1][1] = placedSlot(makeCard(CardType::Biome, 0, monsterBiome));
  } else if (level == 6) {
    board[totalRows - 1][1] = placedSlot(makeCard(CardType::EndCard, 0, Cards::End));
    result.hasEndCard = true;
  } else {
    // Biome choices by count (web): 1 -> centre, 2 -> edges, >=3 -> all.
    const auto& choices = exitBiomeChoices;
    if (choices.size() == 1) {
      board[totalRows - 1][1] = placedSlot(makeCard(CardType::Biome, 0, choices[0]));
    } else if (choices.size() == 2) {
      board[totalRows - 1][0] = placedSlot(makeCard(CardType::Biome, 0, choices[0]));
      board[totalRows - 1][2] = placedSlot(makeCard(CardType::Biome, 0, choices[1]));
    } else if (choices.size() >= 3) {
      for (int col = 0; col < 3; ++col) {
        board[totalRows - 1][col] = placedSlot(makeCard(CardType::Biome, 0, choices[col]));
      }
    }
    // No choices (degenerate inputs): last row stays empty, as before.
  }

  // Step 5: Second-to-last row — BOSS monster in center slot (main board
  // only). Guarded to rows >= 3 so degenerate configs (rows 1-2 from
  // scenario/sim overrides) can never index out of bounds.
  int bossRow = totalRows - 2;
  if (!inChest && !config.monsterValues.empty() && bossRow >= 1) {
    int bossValue = config.monsterValues.back();
    board[bossRow][1] = placedSlot(makeCard(CardType::Monster, bossValue, Cards::Boss));
  }

  // Step 6: Fill remaining rows with weighted random types. Row patterns
  // are the web reachability guarantee (T043): 1 card -> centre only,
  // 2 cards -> one of {0,1}/{0,2}/{1,2}, 3 cards -> all slots. Pre-seeded
  // place/item slots keep their cards and only add reachability. Main
  // boards exclude the boss (r-2) and last (r-1) rows; chest boards
  // exclude only their last row (golden chests have a sparse middle row).
  const int lastSparseRow = inChest ? totalRows - 2 : totalRows - 3;
  for (int row = 1; row <= lastSparseRow; ++row) {
    std::vector<std::pair<int, int>> cardCountRates = {
      {1, config.cardsPerRow[0]},
      {2, config.cardsPerRow[1]},
      {3, config.cardsPerRow[2]},
    };
    int cardCount = weightedPick<int>(cardCountRates, rng);

    static const int kPairs[3][2] = {{0, 1}, {0, 2}, {1, 2}};
    std::vector<int> pattern;
    if (cardCount == 1) {
      pattern = {1};
    } else if (cardCount == 2) {
      uint32_t pick = boundedBelow(rng, 3);
      pattern = {kPairs[pick][0], kPairs[pick][1]};
    } else {
      pattern = {0, 1, 2};
    }

    for (int col : pattern) {
      if (board[row][col].placed) {
        continue; // pre-seeded place/item keeps its card (web !y.card check)
      }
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
