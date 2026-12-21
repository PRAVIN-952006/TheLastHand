#include "card_system.hpp"
#include "tower_system.hpp"

#include <cstdint>
#include <vector>

namespace {

// Cross-compiler deterministic uniform integer in [0, bound - 1] using
// std::mt19937 directly (whose 32-bit sequence is standardized across compilers).
int RandomInt(std::mt19937 &rng, int bound) {
  const uint64_t range = static_cast<uint64_t>(bound);
  const uint64_t limit = (uint64_t{1} << 32) - ((uint64_t{1} << 32) % range);
  uint64_t value = rng();
  while (value >= limit) {
    value = rng();
  }
  return static_cast<int>(value % range);
}

bool MatchesTarget(const std::string &target, const std::string &towerId) {
  return target == "all" || target == "any" || towerId == target;
}

bool IsEffectUsable(const GameState &state, const Effect &effect) {
  switch (effect.type) {
    case EffectType::CoinMult:
      return true;

    case EffectType::Buff:
      for (const Slot &slot : state.slots) {
        if (!slot.tower || !slot.tower->def) continue;
        if (MatchesTarget(effect.target, slot.tower->def->id)) {
          return true;
        }
      }
      return false;

    case EffectType::LevelUp:
      for (const Slot &slot : state.slots) {
        if (!slot.tower || !slot.tower->def) continue;
        if (MatchesTarget(effect.target, slot.tower->def->id) &&
            slot.tower->level < kTowerLevels) {
          return true;
        }
      }
      return false;

    case EffectType::Merge: {
      const int numSlots = static_cast<int>(state.slots.size());
      for (int i = 0; i < numSlots; ++i) {
        for (int j = i + 1; j < numSlots; ++j) {
          if (!CanMerge(state, i, j)) continue;
          if (MatchesTarget(effect.target, state.slots[i].tower->def->id) ||
              MatchesTarget(effect.target, state.slots[j].tower->def->id)) {
            return true;
          }
        }
      }
      return false;
    }

    case EffectType::ChangeTower:
      for (const Slot &slot : state.slots) {
        if (!slot.tower || !slot.tower->def) continue;
        const std::string &id = slot.tower->def->id;
        if (MatchesTarget(effect.target, id) && id != effect.to) {
          return true;
        }
      }
      return false;
  }
  return false;
}

bool IsCardUsable(const GameState &state, const CardDef &card) {
  if (card.pool == kPoolLevelEnd) {
    return true;
  }
  for (const Effect &effect : card.effects) {
    if (!IsEffectUsable(state, effect)) {
      return false;
    }
  }
  return true;
}

}  // namespace

void OfferCards(GameState &state, const std::string &pool, int count) {
  state.offered.clear();
  if (count <= 0) return;

  std::vector<const CardDef *> candidates;
  for (const CardDef *card : state.data.CardsInPool(pool)) {
    if (card->weight > 0 && IsCardUsable(state, *card)) {
      candidates.push_back(card);
    }
  }

  for (int drawn = 0; drawn < count && !candidates.empty(); ++drawn) {
    int totalWeight = 0;
    for (const CardDef *card : candidates) {
      totalWeight += card->weight;
    }
    if (totalWeight <= 0) break;

    int roll = RandomInt(state.rng, totalWeight);

    size_t picked = 0;
    for (size_t i = 0; i < candidates.size(); ++i) {
      roll -= candidates[i]->weight;
      if (roll < 0) {
        picked = i;
        break;
      }
    }

    state.offered.push_back(candidates[picked]->id);
    candidates.erase(candidates.begin() + static_cast<std::ptrdiff_t>(picked));
  }
}

bool PickCard(GameState &state, int index) {
  (void)state;
  (void)index;
  // TODO(card): see card_system.hpp.
  return false;
}

bool ChooseTower(GameState &state, int slot) {
  (void)state;
  (void)slot;
  // TODO(card): see card_system.hpp.
  return false;
}

bool CanChooseTower(const GameState &state, int slot) {
  (void)state;
  (void)slot;
  // TODO(card): see card_system.hpp.
  return false;
}

void ApplyEffect(GameState &state, const Effect &effect) {
  if (effect.type == EffectType::Buff) {
    StatMods &mods = (effect.target == "all" || effect.target == "any")
                         ? state.globalMods
                         : state.typeMods[effect.target];
    switch (effect.stat) {
      case BuffStat::Damage:
        mods.damage *= effect.value;
        break;
      case BuffStat::Range:
        mods.range *= effect.value;
        break;
      case BuffStat::FireRate:
        mods.fireRate *= effect.value;
        break;
    }
  } else if (effect.type == EffectType::CoinMult) {
    state.coinMult *= effect.value;
  }
}

bool ReplaceJoker(GameState &state, int jokerIndex) {
  (void)state;
  (void)jokerIndex;
  // TODO(card): see card_system.hpp.
  return false;
}

void RevertEffect(GameState &state, const Effect &effect) {
  if (effect.type == EffectType::Buff) {
    StatMods &mods = (effect.target == "all" || effect.target == "any")
                         ? state.globalMods
                         : state.typeMods[effect.target];
    switch (effect.stat) {
      case BuffStat::Damage:
        mods.damage /= effect.value;
        break;
      case BuffStat::Range:
        mods.range /= effect.value;
        break;
      case BuffStat::FireRate:
        mods.fireRate /= effect.value;
        break;
    }
  } else if (effect.type == EffectType::CoinMult) {
    state.coinMult /= effect.value;
  }
}
