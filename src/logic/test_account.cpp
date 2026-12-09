// src/logic/test_account.cpp — Unit tests for account system
#include "core/slugs.h"
#include "doctest/doctest.h"
#include "logic/account.h"

using namespace game;
using namespace game::logic;

using game::Lang::English;
using game::Lang::French;

TEST_CASE("createDefaultAccount") {
  Account account = createDefaultAccount();

  SUBCASE("Gold starts at 0") {
    CHECK(account.gold == 0);
  }

  SUBCASE("Language defaults to English") {
    CHECK(account.language == English);
  }

  SUBCASE("Has 4 heroes") {
    CHECK(account.heroes.size() == 4);
  }

  SUBCASE("Headless Knight is default hero") {
    CHECK(account.heroes[0].slug == Heroes::HeadlessKnight);
    CHECK(account.heroes[0].locked == false);
    CHECK(account.heroes[0].cost == 0);
    CHECK(account.heroes[0].lifeMax == 15);
    CHECK(account.heroes[0].shield == 0);
    CHECK(account.heroes[0].bag.size() == 2);
  }

  SUBCASE("Thief starts locked") {
    CHECK(account.heroes[1].slug == Heroes::Thief);
    CHECK(account.heroes[1].locked == true);
    CHECK(account.heroes[1].cost == 50);
    CHECK(account.heroes[1].lifeMax == 12);
  }

  SUBCASE("Harpy starts locked") {
    CHECK(account.heroes[2].slug == Heroes::Harpy);
    CHECK(account.heroes[2].locked == true);
    CHECK(account.heroes[2].cost == 100);
  }

  SUBCASE("Warrior starts locked with shield") {
    CHECK(account.heroes[3].slug == Heroes::Warrior);
    CHECK(account.heroes[3].locked == true);
    CHECK(account.heroes[3].cost == 200);
    CHECK(account.heroes[3].shield == 10);
  }
}

TEST_CASE("unlockHero") {
  Account account = createDefaultAccount();
  account.gold = 100;

  SUBCASE("Unlock hero with enough gold") {
    bool result = unlockHero(account.heroes[1], account);
    CHECK(result == true);
    CHECK(account.heroes[1].locked == false);
    CHECK(account.gold == 50);
  }

  SUBCASE("Unlock hero with exactly enough gold") {
    account.gold = 50;
    bool result = unlockHero(account.heroes[1], account);
    CHECK(result == true);
    CHECK(account.gold == 0);
  }

  SUBCASE("Fail with insufficient gold") {
    account.gold = 30;
    bool result = unlockHero(account.heroes[1], account);
    CHECK(result == false);
    CHECK(account.heroes[1].locked == true);
    CHECK(account.gold == 30);
  }

  SUBCASE("Fail when hero already unlocked") {
    bool result = unlockHero(account.heroes[0], account);
    CHECK(result == false);
    CHECK(account.gold == 100);
  }

  SUBCASE("Unlock multiple heroes sequentially") {
    account.gold = 350;
    unlockHero(account.heroes[1], account);
    CHECK(account.gold == 300);
    unlockHero(account.heroes[2], account);
    CHECK(account.gold == 200);
    unlockHero(account.heroes[3], account);
    CHECK(account.gold == 0);
  }
}

TEST_CASE("spendGold") {
  Account account = createDefaultAccount();
  account.gold = 100;

  SUBCASE("Spend valid amount") {
    bool result = spendGold(account, 30);
    CHECK(result == true);
    CHECK(account.gold == 70);
  }

  SUBCASE("Spend exact amount") {
    bool result = spendGold(account, 100);
    CHECK(result == true);
    CHECK(account.gold == 0);
  }

  SUBCASE("Fail with insufficient gold") {
    bool result = spendGold(account, 200);
    CHECK(result == false);
    CHECK(account.gold == 100);
  }

  SUBCASE("Fail with zero amount") {
    bool result = spendGold(account, 0);
    CHECK(result == false);
    CHECK(account.gold == 100);
  }

  SUBCASE("Fail with negative amount") {
    bool result = spendGold(account, -10);
    CHECK(result == false);
    CHECK(account.gold == 100);
  }
}

TEST_CASE("addGold") {
  Account account = createDefaultAccount();

  SUBCASE("Add positive amount") {
    addGold(account, 50);
    CHECK(account.gold == 50);
  }

  SUBCASE("Add zero does nothing") {
    addGold(account, 0);
    CHECK(account.gold == 0);
  }

  SUBCASE("Add negative does nothing") {
    addGold(account, -10);
    CHECK(account.gold == 0);
  }

  SUBCASE("Gold accumulates") {
    addGold(account, 30);
    addGold(account, 20);
    CHECK(account.gold == 50);
  }
}

TEST_CASE("save/load round-trip") {
  SUBCASE("Default account round-trips") {
    Account original = createDefaultAccount();
    original.gold = 250;
    std::string json = saveAccount(original);
    Account loaded = loadAccount(json);

    CHECK(loaded.gold == 250);
    CHECK(loaded.language == English);
    CHECK(loaded.heroes.size() == 4);
    CHECK(loaded.heroes[0].slug == original.heroes[0].slug);
    CHECK(loaded.heroes[0].locked == original.heroes[0].locked);
    CHECK(loaded.heroes[0].lifeMax == original.heroes[0].lifeMax);
    CHECK(loaded.heroes[0].shield == original.heroes[0].shield);
    CHECK(loaded.heroes[0].bag == original.heroes[0].bag);
    CHECK(loaded.heroes[1].slug == original.heroes[1].slug);
    CHECK(loaded.heroes[1].locked == original.heroes[1].locked);
    CHECK(loaded.heroes[1].cost == original.heroes[1].cost);
  }

  SUBCASE("Modified account round-trips") {
    Account account = createDefaultAccount();
    account.gold = 500;
    account.language = French;
    unlockHero(account.heroes[1], account);
    account.heroes[0].life = 10;
    account.heroes[0].gold = 25;

    std::string json = saveAccount(account);
    Account loaded = loadAccount(json);

    CHECK(loaded.gold == 450);
    CHECK(loaded.language == French);
    CHECK(loaded.heroes[0].life == 10);
    CHECK(loaded.heroes[0].gold == 25);
    CHECK(loaded.heroes[1].locked == false);
  }

  SUBCASE("Invalid JSON returns default account") {
    Account loaded = loadAccount("not valid json {{{");
    CHECK(loaded.gold == 0);
    CHECK(loaded.heroes.size() == 4);
    CHECK(loaded.language == English);
  }

  SUBCASE("Empty JSON returns default account") {
    Account loaded = loadAccount("");
    CHECK(loaded.gold == 0);
    CHECK(loaded.heroes.size() == 4);
  }
}

TEST_CASE("classifyAccountJson") {
  SUBCASE("serialized default account is Valid") {
    CHECK(classifyAccountJson(saveAccount(createDefaultAccount())) == AccountJsonStatus::Valid);
  }

  SUBCASE("invalid and truncated JSON is Invalid") {
    CHECK(classifyAccountJson("not valid json {{{") == AccountJsonStatus::Invalid);
    CHECK(classifyAccountJson("") == AccountJsonStatus::Invalid);
    CHECK(classifyAccountJson("{\"gold\":") == AccountJsonStatus::Invalid);
    CHECK(classifyAccountJson("[1,2]") == AccountJsonStatus::Invalid);
    CHECK(classifyAccountJson("\"text\"") == AccountJsonStatus::Invalid);
  }

  SUBCASE("embedded NUL is Invalid") {
    std::string withNul = "{\"gold\":0}";
    withNul.push_back('\0');
    CHECK(classifyAccountJson(withNul) == AccountJsonStatus::Invalid);
  }

  SUBCASE("valid but incomplete JSON is Partial, not Valid") {
    CHECK(classifyAccountJson("{}") == AccountJsonStatus::Partial);
    CHECK(classifyAccountJson("{\"gold\":10}") == AccountJsonStatus::Partial);
    CHECK(
      classifyAccountJson("{\"gold\":10,\"config\":{\"lang\":\"en\"}}") ==
      AccountJsonStatus::Partial
    );
  }

  // One fully-valid hero, reused so each defect below is isolated.
  const std::string validHero = "[{\"slug\":\"thief\",\"locked\":true,\"life\":12,\"life_max\":12,"
                                "\"shield\":0,\"gold\":0,\"bag\":[],\"cost\":50}]";

  SUBCASE("wrongly typed fields are Partial so originals are preserved") {
    CHECK(
      classifyAccountJson(
        "{\"gold\":\"lots\",\"config\":{\"lang\":\"en\"},\"collection\":{\"heroes\":" + validHero +
        ",\"cards\":[]}}"
      ) == AccountJsonStatus::Partial
    );
    CHECK(
      classifyAccountJson(
        "{\"gold\":1.5,\"config\":{\"lang\":\"en\"},\"collection\":{\"heroes\":" + validHero +
        ",\"cards\":[]}}"
      ) == AccountJsonStatus::Partial
    );
  }

  SUBCASE("hero missing a required field is Partial") {
    CHECK(
      classifyAccountJson(
        "{\"gold\":0,\"config\":{\"lang\":\"fr\"},\"collection\":{\"heroes\":[{\"slug\":"
        "\"thief\"}],\"cards\":[]}}"
      ) == AccountJsonStatus::Partial
    );
  }

  SUBCASE("empty heroes list is Partial (lockout guard)") {
    CHECK(
      classifyAccountJson(
        "{\"gold\":0,\"config\":{\"lang\":\"en\"},\"collection\":{\"heroes\":[],"
        "\"cards\":[]}}"
      ) == AccountJsonStatus::Partial
    );
  }

  SUBCASE("empty hero slug is Partial") {
    CHECK(
      classifyAccountJson(
        "{\"gold\":0,\"config\":{\"lang\":\"en\"},\"collection\":{\"heroes\":[{\"slug\":"
        "\"\",\"locked\":true,\"life\":1,\"life_max\":1,\"shield\":0,\"gold\":0,\"bag\":[],"
        "\"cost\":0}],\"cards\":[]}}"
      ) == AccountJsonStatus::Partial
    );
  }

  SUBCASE("out-of-range and fractional ints are Partial") {
    CHECK(
      classifyAccountJson(
        "{\"gold\":2147483648,\"config\":{\"lang\":\"en\"},\"collection\":{\"heroes\":" +
        validHero + ",\"cards\":[]}}"
      ) == AccountJsonStatus::Partial
    );
    CHECK(
      classifyAccountJson(
        "{\"gold\":18446744073709551615,\"config\":{\"lang\":\"en\"},\"collection\":"
        "{\"heroes\":" +
        validHero + ",\"cards\":[]}}"
      ) == AccountJsonStatus::Partial
    );
    CHECK(
      classifyAccountJson(
        "{\"gold\":-2147483649,\"config\":{\"lang\":\"en\"},\"collection\":{\"heroes\":" +
        validHero + ",\"cards\":[]}}"
      ) == AccountJsonStatus::Partial
    );
  }

  SUBCASE("escaped NUL in parsed strings is Partial") {
    CHECK(
      classifyAccountJson(
        "{\"gold\":0,\"config\":{\"lang\":\"en\\u0000\"},\"collection\":{\"heroes\":" + validHero +
        ",\"cards\":[]}}"
      ) == AccountJsonStatus::Partial
    );
  }

  SUBCASE("non-object config or collection is Partial") {
    CHECK(
      classifyAccountJson(
        "{\"gold\":0,\"config\":\"en\",\"collection\":{\"heroes\":" + validHero + ",\"cards\":[]}}"
      ) == AccountJsonStatus::Partial
    );
    CHECK(
      classifyAccountJson("{\"gold\":0,\"config\":{\"lang\":\"en\"},\"collection\":[]}") ==
      AccountJsonStatus::Partial
    );
  }

  SUBCASE("complete French save is Valid and loads French") {
    Account account = createDefaultAccount();
    account.gold = 77;
    account.language = French;
    const std::string json = saveAccount(account);
    CHECK(classifyAccountJson(json) == AccountJsonStatus::Valid);
    CHECK(loadAccount(json).language == French);
    CHECK(loadAccount(json).gold == 77);
  }
}
