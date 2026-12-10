// src/logic/items.h — Item effects and modifier calculation functions
// Pure game logic layer: no raylib includes
#pragma once

#include "core/components.h"
#include "core/entities.h"
#include "core/types.h"

#include <vector>

namespace game::logic {

struct ComboResult {
  bool triggered;
  std::vector<Card> newItems;
};

// Item lookup utilities
bool hasItem(const std::vector<Card>& items, std::string_view slug);
bool removeFirstItem(std::vector<Card>& items, std::string_view slug);

// Modifier calculations
int getMonsterCardModifier(const std::vector<Card>& items);
int getHealCardModifier(const std::vector<Card>& items);
int getShieldCardModifier(const std::vector<Card>& items);
int getHeroLifeMaxModifier(const std::vector<Card>& items, int heroLifeMax);
int getNbRowsHidden(const std::vector<Card>& items);
// Gold payout multiplier beyond the printed value (T041): resolveGold adds
// the value once more when an amethyst is held (and consumes it), so the
// multiplier is 1 with an amethyst present, else 0 — mirrors resolveGold,
// not a per-amethyst count (allowMultiple=false makes >1 unreachable).
int getGoldCardMultiplier(const std::vector<Card>& items);
// Effective (displayed) card value and its modifier vs the printed value,
// mirroring resolve* math and the web card badge (T041). Types without a
// badge (Item/Drop/Place/Biome/EndCard) return the printed value, modifier 0.
int getCardDisplayValue(const Card& card, const std::vector<Card>& items, int& modifierOut);

// Item combos and effects
ComboResult checkMonsterEggCombo(const std::vector<Card>& items);
void applyAppleEffect(HealthData& health, const std::vector<Card>& items);
void applyRingOfProtection(ShieldData& shield, const std::vector<Card>& items);
// Preconditions: caller must verify shield was depleted before fight
void applyDragonWing(ShieldData& shield);
void applyAthelas(PlayerState& player, std::vector<Card>& items);
bool applyCursedShield(PlayerState& player, const std::vector<Card>& items);
void applyAmethyst(GoldData& gold, std::vector<Card>& items);

} // namespace game::logic
