// src/core/types.h — Core enums and data structs
#pragma once

#include "raylib.h"

#include <array>
#include <string>
#include <vector>

namespace game {

enum class ScreenID { Home, Game, Win, Lose };
enum class GameStatus { NotStarted, NotReady, Ready, HeroDrop, MonsterAttack, Win, Lose };
enum class CardType { Monster, Shield, Heal, Gold, Item, Drop, Place, Biome, EndCard };
enum class Biome { Forest, Cave, EnchantedLands, Desert, Abyss, Underworld };
enum class EffectType { DamageFlash, HealSparkle, CardFlip, GoldCoin, FogFade, ScreenShake };
enum class Sfx { Hit, Shield, Equip, DealCard, Chest, Coins, Lose, Win, None };

struct Card {
  std::string slug;
  CardType cardType;
  int value;
  std::string name;
  std::string description;
  int spriteX, spriteY, spriteW, spriteH;
  // Presentation key resolved at enrichment time (T041): monsters carry
  // "<biome>-<sourceValue>" so the render layer can apply the web CSS
  // illustration transform for the art actually borrowed; empty = default.
  std::string visualSlug;
};

struct Hero {
  std::string slug;
  std::string name;
  std::string description;
  int lifeMax;
  int shield;
  int cost;
  std::vector<std::string> startingItems;
  int spriteX, spriteY, spriteW, spriteH;
  bool locked;
};

struct LevelConfig {
  int rows;
  std::array<int, 3> cardsPerRow;
  int monsterRate;
  int shieldRate;
  int healRate;
  int goldRate;
  int itemRate;
  std::vector<int> monsterValues;
};

struct CardEffect {
  int damage;
  int healed;
  int goldEarned;
  int shieldGained;
  std::string message;
  Sfx soundEffect = Sfx::None;
  bool monsterAttacked = false;
  // Enriched trace fields (T039): populated by resolveMonster from
  // CombatResult so debug traces/sim reports never re-derive combat math.
  // hpDamage is the overflow that reached HP after shield absorption.
  // Caveats: shieldAbsorbed+shieldRemaining need not sum to the pre-fight
  // shield (Ring of Courage adds +5 to remaining; Dragon Wing replaces
  // effective shield with the wing count). `dodged` is currently always
  // false — an invisibility-cloak dodge surfaces as monsterAttacked=false
  // through playCard, or no passive attack in checkMonsterPlay. The
  // passive monster's own breakdown is not returned here; consumers diff
  // before/after summaries (see logic::TurnTrace).
  int shieldAbsorbed = 0;
  int shieldRemaining = 0;
  int hpDamage = 0;
  bool dodged = false;
};

struct Button {
  Rectangle bounds = {0, 0, 0, 0};
  std::string text;
  bool hovered = false;
  std::string textureKey;
};

struct HeroSave {
  std::string slug;
  bool locked = true;
  int life = 0;
  int lifeMax = 0;
  int shield = 0;
  int gold = 0;
  std::vector<std::string> bag;
  int cost = 0;
};

struct Account {
  int gold = 0;
  std::vector<HeroSave> heroes;
  std::string language;
};

} // namespace game
