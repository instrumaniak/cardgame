// src/logic/test_integration.cpp — Integration tests for combat + items interaction
#include "core/slugs.h"
#include "doctest/doctest.h"
#include "logic/card_effects.h"
#include "logic/turn_flow.h"

#include <random>

using namespace game;
using namespace game::logic;

static Card makeItem(std::string_view slug) {
  Card card;
  card.slug = std::string(slug);
  card.cardType = CardType::Item;
  card.value = 0;
  card.name = std::string(slug);
  card.description = "";
  return card;
}

static PlayerState makePlayer(int hp, int maxHp, int shield) {
  PlayerState player;
  player.health = {hp, maxHp};
  player.shield = {shield};
  player.gold = {0};
  player.athelasUsed = false;
  return player;
}

static Card makeMonster(int value) {
  Card card;
  card.slug = std::string(Cards::Forest);
  card.cardType = CardType::Monster;
  card.value = value;
  card.name = "Forest Monster";
  card.description = "";
  return card;
}

static GameState makeGame() {
  GameState gs;
  gs.player = makePlayer(20, 20, 0);
  gs.board.resize(3, std::vector<CardSlot>(3));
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

TEST_CASE("integration — cursed shield caps health through monster damage flow") {
  std::mt19937 rng(42);

  SUBCASE("playCard on monster with cursed shield clamps HP to effective max 1") {
    GameState gs = makeGame();
    gs.player.inventory.items.push_back(makeItem(Cards::CursedShield));
    placeCard(gs, 0, 1, makeMonster(5));

    playCard(gs, 0, 1, rng);

    CHECK(gs.player.health.current == 1);
    CHECK(gs.player.shield.value == 0);
    CHECK(gs.status == GameStatus::Ready);
    CHECK(gs.currentRow == 1);
  }

  SUBCASE("resolveMonster — cursed shield with ring-of-courage grants shield at 1 HP") {
    PlayerState player = makePlayer(6, 20, 0);
    std::vector<Card> items = {
      makeItem(Cards::CursedShield),
      makeItem(Cards::RingOfCourage),
    };

    resolveMonster(makeMonster(5), player, items);

    CHECK(player.health.current == 1);
    CHECK(player.shield.value == 5);
  }
}

TEST_CASE("integration — athelas prevents lethal monster damage") {
  std::mt19937 rng(42);

  SUBCASE("playCard monster deals lethal damage — athelas saves and is consumed") {
    GameState gs = makeGame();
    gs.player.health.current = 5;
    gs.player.inventory.items.push_back(makeItem(Cards::Athelas));
    placeCard(gs, 0, 1, makeMonster(5));

    playCard(gs, 0, 1, rng);

    CHECK(gs.player.health.current == 1);
    CHECK(gs.player.athelasUsed == true);
    CHECK(gs.player.inventory.items.empty());
    CHECK(gs.status == GameStatus::Ready);
    CHECK(gs.currentRow == 1);
  }

  SUBCASE("athelas combined with shield absorbs partial damage first") {
    PlayerState player = makePlayer(2, 20, 3);
    std::vector<Card> items = {makeItem(Cards::Athelas)};

    CardEffect effect = resolveMonster(makeMonster(5), player, items);

    CHECK(effect.damage == 2);
    CHECK(player.health.current == 1);
    CHECK(player.shield.value == 0);
    CHECK(player.athelasUsed == true);
    CHECK(items.empty());
  }
}

TEST_CASE("integration — ring-of-courage triggers with shield and monster-skull") {
  SUBCASE("Skull boosts damage, shield absorbs, ring triggers at exactly 1 HP") {
    PlayerState player = makePlayer(4, 20, 3);
    std::vector<Card> items = {
      makeItem(Cards::RingOfCourage),
      makeItem(Cards::MonsterSkull),
    };

    CardEffect effect = resolveMonster(makeMonster(5), player, items);

    CHECK(effect.damage == 3);
    CHECK(player.health.current == 1);
    CHECK(player.shield.value == 5);
  }

  SUBCASE("Ring bonus does not fire without surviving to exactly 1 HP") {
    PlayerState player = makePlayer(4, 20, 3);
    std::vector<Card> items = {makeItem(Cards::MonsterSkull)};

    resolveMonster(makeMonster(5), player, items);

    CHECK(player.health.current == 1);
    CHECK(player.shield.value == 0);
  }
}
