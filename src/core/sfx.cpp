// src/sfx.cpp — Sound effect playback implementation
#include "sfx.h"

#include <unordered_map>

namespace game {

void playSfx(const ResourceManager& res, Sfx sfx) {
  static const std::unordered_map<Sfx, std::string> sfxMap = {
    {Sfx::Hit, "hit"},
    {Sfx::Shield, "shield"},
    {Sfx::Equip, "equip"},
    {Sfx::DealCard, "deal-card"},
    {Sfx::Chest, "chest"},
    {Sfx::Coins, "coins"},
    {Sfx::Lose, "lose"},
    {Sfx::Win, "win"},
  };

  auto it = sfxMap.find(sfx);
  if (it == sfxMap.end()) {
    return;
  }
  if (!res.hasSnd(it->second)) {
    return;
  }

  const Sound& snd = res.snd(it->second);
  if (IsSoundPlaying(snd)) {
    StopSound(snd);
  }
  PlaySound(snd);
}

} // namespace game
