// src/logic/test_turn_flow.cpp — Unit tests for turn flow orchestrator
#include "core/slugs.h"
#include "doctest/doctest.h"
#include "logic/turn_flow.h"

#include <random>

using namespace game;
using namespace game::logic;

static Card makeCard(CardType type, int value, std::string_view slug) {
  Card card;
  card.slug = std::string(slug);
  card.cardType = type;
  card.value = value;
  card.name = std::string(slug);
  card.description = "";
  return card;
}

static PlayerState makePlayer(int hp, int maxHp, int shield = 0, int gold = 0) {
  PlayerState player;
  player.health = {hp, maxHp};
  player.shield = {shield};
  player.gold = {gold};
  player.athelasUsed = false;
  return player;
}

static GameState makeGame(int rows = 3, int hp = 20, int maxHp = 20) {
  GameState gs;
  gs.player = makePlayer(hp, maxHp);
  gs.board.resize(rows, std::vector<CardSlot>(3));
  gs.status = GameStatus::Ready;
  gs.currentLevel = 1;
  gs.currentRow = 0;
  gs.currentCol = 1;
  gs.goldEarned = 0;
  gs.inChest = false;
  gs.chestRowsRemaining = 0;
  return gs;
}

static void placeCard(GameState& gs, int row, int col, const Card& card) {
  gs.board[row][col] = CardSlot{card, false, false, true};
}

TEST_CASE("playCard — validation") {
  std::mt19937 rng(42);

  SUBCASE("Wrong row does not change state") {
    GameState gs = makeGame();
    Card card = makeCard(CardType::Shield, 5, Cards::WoodenShield);
    placeCard(gs, 0, 1, card);
    CardEffect effect = playCard(gs, 1, 1, rng);
    CHECK(effect.soundEffect == Sfx::None);
    CHECK(gs.player.shield.value == 0);
    CHECK_FALSE(gs.board[0][1].consumed);
  }

  SUBCASE("Non-adjacent column does not change state") {
    GameState gs = makeGame();
    gs.currentCol = 0;
    Card card = makeCard(CardType::Shield, 5, Cards::WoodenShield);
    placeCard(gs, 0, 2, card);
    CardEffect effect = playCard(gs, 0, 2, rng);
    CHECK(effect.soundEffect == Sfx::None);
    CHECK(gs.player.shield.value == 0);
    CHECK_FALSE(gs.board[0][2].consumed);
  }

  SUBCASE("Same column is valid (col == currentCol)") {
    GameState gs = makeGame();
    Card card = makeCard(CardType::Shield, 5, Cards::WoodenShield);
    placeCard(gs, 0, 1, card);
    CardEffect effect = playCard(gs, 0, 1, rng);
    CHECK(effect.soundEffect == Sfx::Shield);
  }

  SUBCASE("Adjacent column is valid (col == currentCol + 1)") {
    GameState gs = makeGame();
    Card card = makeCard(CardType::Shield, 5, Cards::WoodenShield);
    placeCard(gs, 0, 2, card);
    CardEffect effect = playCard(gs, 0, 2, rng);
    CHECK(effect.soundEffect == Sfx::Shield);
  }

  SUBCASE("Consumed slot does not change state") {
    GameState gs = makeGame();
    Card card = makeCard(CardType::Shield, 5, Cards::WoodenShield);
    placeCard(gs, 0, 1, card);
    gs.board[0][1].consumed = true;
    CardEffect effect = playCard(gs, 0, 1, rng);
    CHECK(effect.soundEffect == Sfx::None);
    CHECK(gs.player.shield.value == 0);
  }
}

TEST_CASE("playCard — shield card") {
  std::mt19937 rng(42);

  SUBCASE("Shield card adds shield") {
    GameState gs = makeGame();
    Card card = makeCard(CardType::Shield, 5, Cards::WoodenShield);
    placeCard(gs, 0, 1, card);
    CardEffect effect = playCard(gs, 0, 1, rng);
    CHECK(effect.soundEffect == Sfx::Shield);
    CHECK(gs.player.shield.value == 5);
    CHECK(gs.status == GameStatus::Ready);
    CHECK(gs.board[0][1].consumed);
  }
}

TEST_CASE("playCard — heal card") {
  std::mt19937 rng(42);

  SUBCASE("Heal card restores HP") {
    GameState gs = makeGame(3, 10, 20);
    gs.player.health.current = 5;
    Card card = makeCard(CardType::Heal, 3, Cards::MinorHealingPotion);
    placeCard(gs, 0, 1, card);
    CardEffect effect = playCard(gs, 0, 1, rng);
    CHECK(effect.soundEffect == Sfx::Equip);
    CHECK(gs.player.health.current == 8);
  }

  SUBCASE("Heal caps at max HP") {
    GameState gs = makeGame(3, 18, 20);
    Card card = makeCard(CardType::Heal, 5, Cards::MinorHealingPotion);
    placeCard(gs, 0, 1, card);
    playCard(gs, 0, 1, rng);
    CHECK(gs.player.health.current == 20);
  }
}

TEST_CASE("playCard — gold card") {
  std::mt19937 rng(42);

  SUBCASE("Gold card adds gold") {
    GameState gs = makeGame();
    Card card = makeCard(CardType::Gold, 7, Cards::OneCoin);
    placeCard(gs, 0, 1, card);
    CardEffect effect = playCard(gs, 0, 1, rng);
    CHECK(effect.soundEffect == Sfx::Coins);
    CHECK(gs.player.gold.amount == 7);
  }
}

TEST_CASE("playCard — monster card") {
  std::mt19937 rng(42);

  SUBCASE("Monster card deals damage") {
    GameState gs = makeGame();
    Card card = makeCard(CardType::Monster, 3, Cards::Forest);
    placeCard(gs, 0, 1, card);
    CardEffect effect = playCard(gs, 0, 1, rng);
    CHECK(effect.soundEffect == Sfx::Hit);
    CHECK(gs.player.health.current == 17);
  }
}

TEST_CASE("playCard — item card") {
  std::mt19937 rng(42);

  SUBCASE("Item added to bag") {
    GameState gs = makeGame();
    Card card = makeCard(CardType::Item, 0, Cards::Apple);
    placeCard(gs, 0, 1, card);
    CardEffect effect = playCard(gs, 0, 1, rng);
    CHECK(effect.soundEffect == Sfx::Equip);
    CHECK(gs.player.inventory.items.size() == 1);
    CHECK(gs.player.inventory.items[0].slug == Cards::Apple);
  }
}

TEST_CASE("playCard — drop card") {
  std::mt19937 rng(42);

  SUBCASE("Drop added to bag") {
    GameState gs = makeGame();
    Card card = makeCard(CardType::Drop, 0, Cards::MonsterEgg);
    placeCard(gs, 0, 1, card);
    CardEffect effect = playCard(gs, 0, 1, rng);
    CHECK(effect.soundEffect == Sfx::Chest);
    CHECK(gs.player.inventory.items.size() == 1);
  }
}

TEST_CASE("playCard — carrot effect") {
  std::mt19937 rng(42);

  SUBCASE("Carrot gives +1 HP when moving to different position") {
    GameState gs = makeGame();
    gs.player.health.current = 10;
    gs.player.inventory.items.push_back(makeCard(CardType::Item, 0, Cards::Carrot));
    Card card = makeCard(CardType::Shield, 0, Cards::WoodenShield);
    placeCard(gs, 0, 2, card); // move from col 1 to col 2
    playCard(gs, 0, 2, rng);
    CHECK(gs.player.health.current == 11); // 10 + 1 carrot
  }

  SUBCASE("Carrot does NOT trigger when staying at same position") {
    GameState gs = makeGame();
    gs.player.health.current = 10;
    gs.player.inventory.items.push_back(makeCard(CardType::Item, 0, Cards::Carrot));
    Card card = makeCard(CardType::Shield, 0, Cards::WoodenShield);
    placeCard(gs, 0, 1, card); // stay at col 1
    playCard(gs, 0, 1, rng);
    CHECK(gs.player.health.current == 10); // no carrot bonus
  }
}

TEST_CASE("playCard — HP cap and clamp") {
  std::mt19937 rng(42);

  SUBCASE("HP capped at max after heal") {
    GameState gs = makeGame(3, 19, 20);
    Card card = makeCard(CardType::Heal, 5, Cards::MinorHealingPotion);
    placeCard(gs, 0, 1, card);
    playCard(gs, 0, 1, rng);
    CHECK(gs.player.health.current == 20);
  }

  SUBCASE("HP clamped to 0 minimum") {
    GameState gs = makeGame(3, 1, 20);
    Card card = makeCard(CardType::Monster, 5, Cards::Forest);
    placeCard(gs, 0, 1, card);
    playCard(gs, 0, 1, rng);
    CHECK(gs.player.health.current == 0);
  }

  SUBCASE("Shield clamped to 0 minimum") {
    GameState gs = makeGame();
    gs.player.shield.value = 0;
    Card card = makeCard(CardType::Monster, 5, Cards::Forest);
    placeCard(gs, 0, 1, card);
    playCard(gs, 0, 1, rng);
    CHECK(gs.player.shield.value >= 0);
  }
}

TEST_CASE("playCard — biome card transitions to NotReady") {
  std::mt19937 rng(42);

  GameState gs = makeGame();
  Card card = makeCard(CardType::Biome, 0, Cards::Forest);
  placeCard(gs, 0, 1, card);
  int prevLevel = gs.currentLevel;
  CardEffect effect = playCard(gs, 0, 1, rng);
  CHECK(effect.soundEffect == Sfx::None);
  CHECK(gs.status == GameStatus::NotReady);
  CHECK(gs.currentLevel == prevLevel + 1);
}

TEST_CASE("playCard — place card enters chest") {
  std::mt19937 rng(42);

  GameState gs = makeGame();
  Card card = makeCard(CardType::Place, 0, Cards::Chest);
  placeCard(gs, 0, 1, card);
  CardEffect effect = playCard(gs, 0, 1, rng);
  CHECK(effect.soundEffect == Sfx::Chest);
  CHECK(gs.status == GameStatus::NotReady);
  CHECK(gs.inChest);
  CHECK(gs.chestType == Cards::Chest);
}

TEST_CASE("playCard — biome records visit, adopts biome, applies bonuses (T043)") {
  std::mt19937 rng(42);
  GameState gs = makeGame(3, 5, 20);
  gs.player.inventory.items.push_back(makeCard(CardType::Item, 0, Cards::Apple));
  gs.player.inventory.items.push_back(makeCard(CardType::Item, 0, Cards::RingOfProtection));
  gs.player.inventory.items.push_back(makeCard(CardType::Item, 0, Cards::RingOfProtection));

  placeCard(gs, 0, 1, makeCard(CardType::Biome, 0, Cards::Cave));
  playCard(gs, 0, 1, rng);

  CHECK(gs.currentLevel == 2);
  CHECK(gs.currentBiome == std::string(Cards::Cave));
  CHECK(gs.visitedBiomes.size() == 1);
  CHECK(gs.visitedBiomes[0] == std::string(Cards::Cave));
  CHECK(gs.player.health.current == 15); // apple: +10 on level change
  CHECK(gs.player.shield.value == 10);   // ring of protection: +5 each
}

TEST_CASE("playCard — chest round trip restores main board (T043)") {
  std::mt19937 rng(42);
  GameState gs = makeGame(3, 20, 20);
  placeCard(gs, 0, 1, makeCard(CardType::Place, 0, Cards::Chest));
  placeCard(gs, 1, 1, makeCard(CardType::Gold, 5, Cards::ThreeCoins));
  placeCard(gs, 2, 1, makeCard(CardType::Biome, 0, Cards::End));

  playCard(gs, 0, 1, rng);
  CHECK(gs.inChest);
  CHECK(gs.hasSavedBoard);
  CHECK(gs.savedRow == 0);
  CHECK(gs.savedCol == 1);

  // Swap in a synthetic chest board (as GameScreen generation would).
  gs.board.assign(2, std::vector<CardSlot>(3));
  gs.currentRow = 0;
  gs.currentCol = 1;
  placeCard(gs, 1, 1, makeCard(CardType::Biome, 0, Cards::Forest));

  placeCard(gs, 0, 1, makeCard(CardType::Gold, 3, Cards::ThreeCoins));
  playCard(gs, 0, 1, rng);
  CHECK(gs.inChest);

  playCard(gs, 1, 1, rng); // chest exit biome card
  CHECK_FALSE(gs.inChest);
  CHECK(gs.chestType.empty());
  CHECK_FALSE(gs.hasSavedBoard);
  CHECK(gs.board.size() == 3);
  CHECK(gs.currentRow == 1); // advanced past the chest-entry row
  CHECK(gs.currentCol == 1);
  CHECK(gs.status == GameStatus::Ready);
  CHECK(gs.board[0][1].consumed); // entry slot stayed consumed
  CHECK_FALSE(gs.board[1][1].consumed);
}

TEST_CASE("playCard — chest exit without snapshot regenerates main (T043)") {
  std::mt19937 rng(42);
  GameState gs = makeGame(2, 20, 20);
  gs.inChest = true;
  gs.chestType = std::string(Cards::Chest);
  placeCard(gs, 1, 1, makeCard(CardType::Biome, 0, Cards::Forest));

  gs.currentRow = 1;
  playCard(gs, 1, 1, rng);
  CHECK_FALSE(gs.inChest);
  CHECK(gs.status == GameStatus::NotReady);
}

TEST_CASE("playCard — end card triggers win") {
  std::mt19937 rng(42);

  GameState gs = makeGame();
  gs.player.gold.amount = 100;
  Card card = makeCard(CardType::EndCard, 0, Cards::End);
  placeCard(gs, 0, 1, card);
  CardEffect effect = playCard(gs, 0, 1, rng);
  CHECK(effect.soundEffect == Sfx::Win);
  CHECK(gs.status == GameStatus::Win);
  CHECK(gs.goldEarned == 100);
}

TEST_CASE("isEmptySlot: unused slots vs legitimate zero-value cards") {
  CardSlot empty;
  CHECK(isEmptySlot(empty));

  for (CardType type : {CardType::Item, CardType::Place, CardType::Biome, CardType::EndCard}) {
    CardSlot real;
    real.card.cardType = type;
    real.card.value = 0;
    real.card.slug = "something";
    real.placed = true;
    CHECK(!isEmptySlot(real));
  }
}

TEST_CASE("playCard — production-shaped end card wins the game") {
  std::mt19937 rng(42);

  GameState gs = makeGame();
  Card endCard;
  endCard.slug = std::string(Cards::End);
  endCard.cardType = CardType::EndCard;
  endCard.value = 0;
  endCard.name = ""; // production makeCard leaves name empty
  placeCard(gs, 0, 1, endCard);
  gs.currentRow = 0;
  gs.currentCol = 1;

  CardEffect effect = playCard(gs, 0, 1, rng);
  (void)effect;
  CHECK(gs.status == GameStatus::Win);
  CHECK(gs.goldEarned == gs.player.gold.amount);
}

TEST_CASE("playCard — monsterAttacked reflects passive attack outcome") {
  SUBCASE("monster attack") {
    std::mt19937 rng(42);
    GameState gs = makeGame(3);
    placeCard(gs, 0, 1, makeCard(CardType::Gold, 1, Cards::OneCoin));
    placeCard(gs, 1, 1, makeCard(CardType::Monster, 3, Cards::Forest));

    CardEffect effect = playCard(gs, 0, 1, rng);
    CHECK(effect.monsterAttacked);
  }

  SUBCASE("invisibility-cloak dodge") {
    std::mt19937 rng(42);
    GameState gs = makeGame(3);
    gs.player.health.current = 10;
    gs.player.inventory.items.push_back(makeCard(CardType::Item, 0, Cards::InvisibilityCloak));
    placeCard(gs, 0, 1, makeCard(CardType::Gold, 1, Cards::OneCoin));
    placeCard(gs, 1, 1, makeCard(CardType::Monster, 3, Cards::Forest));

    CardEffect effect = playCard(gs, 0, 1, rng);
    CHECK_FALSE(effect.monsterAttacked);
    CHECK(gs.player.health.current == 10);
  }
}

TEST_CASE("checkMonsterPlay — no monster below") {
  std::mt19937 rng(42);

  GameState gs = makeGame(3);
  // Row 1 is empty (default)
  gs.currentRow = 0;
  gs.currentCol = 1;
  gs.status = GameStatus::HeroDrop;
  checkMonsterPlay(gs, rng);
  CHECK(gs.status == GameStatus::Ready);
  CHECK(gs.currentRow == 1);
  // An empty slot is not a monster — no passive damage, slot untouched.
  CHECK(gs.player.health.current == 20);
  CHECK(isEmptySlot(gs.board[1][1]));
  CHECK_FALSE(gs.board[1][1].consumed);
}

TEST_CASE("checkMonsterPlay — monster in row below") {
  std::mt19937 rng(42);

  GameState gs = makeGame(3);
  gs.player.health.current = 20;
  // Place monster in row 1, col 1 (below hero at row 0, col 1)
  Card monster = makeCard(CardType::Monster, 3, Cards::Forest);
  placeCard(gs, 1, 1, monster);
  gs.currentRow = 0;
  gs.currentCol = 1;
  gs.status = GameStatus::HeroDrop;

  CHECK(checkMonsterPlay(gs, rng));

  CHECK(gs.status == GameStatus::Ready);
  CHECK(gs.currentRow == 1);
  CHECK(gs.player.health.current == 17); // 20 - 3
  // Monster slot should have been replaced with loot (card changed)
  CHECK(gs.board[1][1].card.slug != Cards::Forest);
}

TEST_CASE("checkMonsterPlay — invisibility cloak dodges") {
  std::mt19937 rng(42);

  GameState gs = makeGame(3);
  gs.player.health.current = 10; // even HP
  gs.player.inventory.items.push_back(makeCard(CardType::Item, 0, Cards::InvisibilityCloak));
  Card monster = makeCard(CardType::Monster, 5, Cards::Forest);
  placeCard(gs, 1, 1, monster);
  gs.currentRow = 0;
  gs.currentCol = 1;
  gs.status = GameStatus::HeroDrop;

  CHECK_FALSE(checkMonsterPlay(gs, rng));

  CHECK(gs.player.health.current == 10); // no damage taken
  CHECK(gs.status == GameStatus::Ready);
}

TEST_CASE("checkMonsterPlay — invisibility cloak does NOT dodge with odd HP") {
  std::mt19937 rng(42);

  GameState gs = makeGame(3);
  gs.player.health.current = 11; // odd HP
  gs.player.inventory.items.push_back(makeCard(CardType::Item, 0, Cards::InvisibilityCloak));
  Card monster = makeCard(CardType::Monster, 5, Cards::Forest);
  placeCard(gs, 1, 1, monster);
  gs.currentRow = 0;
  gs.currentCol = 1;
  gs.status = GameStatus::HeroDrop;

  checkMonsterPlay(gs, rng);

  CHECK(gs.player.health.current == 6); // 11 - 5 damage taken
}

TEST_CASE("nextTurn — death without athelas") {
  GameState gs = makeGame();
  gs.player.health.current = 0;
  nextTurn(gs);
  CHECK(gs.status == GameStatus::Lose);
}

TEST_CASE("nextTurn — athelas saves from death") {
  GameState gs = makeGame();
  gs.player.health.current = 0;
  gs.player.inventory.items.push_back(makeCard(CardType::Item, 0, Cards::Athelas));
  nextTurn(gs);
  CHECK(gs.player.health.current == 1);
  CHECK(gs.status == GameStatus::Ready);
  CHECK(gs.currentRow == 1);
  // Athelas should be removed from bag
  bool found = false;
  for (const auto& item : gs.player.inventory.items) {
    if (item.slug == Cards::Athelas) {
      found = true;
    }
  }
  CHECK_FALSE(found);
}

TEST_CASE("nextTurn — normal advance") {
  GameState gs = makeGame();
  gs.player.health.current = 10;
  gs.currentRow = 0;
  nextTurn(gs);
  CHECK(gs.status == GameStatus::Ready);
  CHECK(gs.currentRow == 1);
}

TEST_CASE("die — sets Lose status and returns gold reward") {
  GameState gs = makeGame();
  gs.player.gold.amount = 50;
  int reward = die(gs);
  CHECK(gs.status == GameStatus::Lose);
  CHECK(reward == 25);
  CHECK(gs.goldEarned == 25);
}

TEST_CASE("Full turn sequence — shield card then ready") {
  std::mt19937 rng(42);

  GameState gs = makeGame(3);
  Card shield = makeCard(CardType::Shield, 4, Cards::WoodenShield);
  placeCard(gs, 0, 1, shield);

  bool ok = playCard(gs, 0, 1, rng).soundEffect != Sfx::None;
  CHECK(ok);
  CHECK(gs.status == GameStatus::Ready); // no monster below → ready
  CHECK(gs.currentRow == 1);
  CHECK(gs.player.shield.value == 4);
}

TEST_CASE("Full turn sequence — monster kill then loot") {
  std::mt19937 rng(42);

  GameState gs = makeGame(3);
  gs.player.health.current = 20;
  Card shield = makeCard(CardType::Shield, 5, Cards::WoodenShield);
  placeCard(gs, 0, 1, shield);
  Card monster = makeCard(CardType::Monster, 3, Cards::Forest);
  placeCard(gs, 1, 1, monster);

  playCard(gs, 0, 1, rng);
  CHECK(gs.status == GameStatus::Ready);
  CHECK(gs.currentRow == 1);
  // Shield absorbs the 3 damage → health stays 20, shield drops to 2
  CHECK(gs.player.health.current == 20);
  CHECK(gs.player.shield.value == 2);
}

TEST_CASE("Full turn sequence — loot is valid type") {
  std::mt19937 rng(42);

  GameState gs = makeGame(3);
  gs.player.health.current = 20;
  Card monster = makeCard(CardType::Monster, 3, Cards::Forest);
  placeCard(gs, 1, 1, monster);
  gs.currentRow = 0;
  gs.currentCol = 1;

  checkMonsterPlay(gs, rng);

  CardType lootType = gs.board[1][1].card.cardType;
  CHECK(lootType != CardType::Item);
  CHECK(lootType != CardType::Place);
  CHECK(lootType != CardType::EndCard);
}

TEST_CASE("Full turn sequence — egg combo triggers through playCard") {
  std::mt19937 rng(42);

  GameState gs = makeGame(3);
  // Preload 2 eggs into bag
  gs.player.inventory.items.push_back(makeCard(CardType::Drop, 0, Cards::MonsterEgg));
  gs.player.inventory.items.push_back(makeCard(CardType::Drop, 0, Cards::MonsterEgg));

  // Drop a 3rd egg
  Card egg = makeCard(CardType::Drop, 0, Cards::MonsterEgg);
  placeCard(gs, 0, 1, egg);
  CardEffect effect = playCard(gs, 0, 1, rng);
  CHECK(effect.soundEffect == Sfx::Chest);

  // Combo should have fired: 3 eggs → 1 omelette
  CHECK(gs.player.inventory.items.size() == 1);
  CHECK(gs.player.inventory.items[0].slug == Cards::Omelette);
}
