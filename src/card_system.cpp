#include "card_system.hpp"
#include "game.hpp"
#include "joker_system.hpp"
#include "tower_system.hpp"

#include <cstdint>
#include <vector>

namespace {

// Cross-compiler deterministic uniform integer in [0, bound - 1] using
// std::mt19937 directly (whose 32-bit sequence is standardized across
// compilers).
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
      if (!slot.tower || !slot.tower->def)
        continue;
      if (MatchesTarget(effect.target, slot.tower->def->id)) {
        return true;
      }
    }
    return false;

  case EffectType::LevelUp:
    for (const Slot &slot : state.slots) {
      if (!slot.tower || !slot.tower->def)
        continue;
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
        if (!CanMerge(state, i, j))
          continue;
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
      if (!slot.tower || !slot.tower->def)
        continue;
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

} // namespace

void OfferCards(GameState &state, const std::string &pool, int count) {
  state.offered.clear();
  if (count <= 0)
    return;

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
    if (totalWeight <= 0)
      break;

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
  if ((state.phase != Phase::WaveReward && state.phase != Phase::LevelReward) ||
      state.pending.Active() || !state.pendingJoker.empty() || index < 0 ||
      index >= static_cast<int>(state.offered.size()))
    return false;

  const CardDef *picked = state.data.FindCard(state.offered[index]);
  if (!picked) return false;
  const CardDef &card = *picked;
  if (card.pool == kPoolLevelEnd) {
    // The joker track supplies this command.
    bool PickJoker(GameState &, const CardDef &);
    return PickJoker(state, card);
  }

  for (int i = 0; i < static_cast<int>(card.effects.size()); ++i) {
    const Effect &effect = card.effects[i];
    if (effect.type == EffectType::LevelUp || effect.type == EffectType::Merge ||
        effect.type == EffectType::ChangeTower) {
      state.pending = {card.id, i, {}};
      return true;
    }
    ApplyEffect(state, effect);
  }
  FireJokers(state, {JokerEvent::CardPlayed, &card});
  FinishReward(state);
  return true;
}

bool ChooseTower(GameState &state, int slot) {
  if (!CanChooseTower(state, slot)) return false;

  PendingPick &pick = state.pending;
  const CardDef &card = *state.data.FindCard(pick.cardId);
  const Effect &effect = card.effects[pick.effect];
  pick.slots.push_back(slot);
  if (effect.type == EffectType::Merge && pick.slots.size() == 1) return true;

  if (effect.type == EffectType::LevelUp)
    LevelUpTower(state, slot);
  else if (effect.type == EffectType::ChangeTower)
    ChangeTowerType(state, slot, effect.to);
  else
    MergeTowers(state, pick.slots[0], pick.slots[1], effect);

  // Resume after the completed effect, without replaying earlier buffs.
  pick.slots.clear();
  while (++pick.effect < static_cast<int>(card.effects.size())) {
    const Effect &next = card.effects[pick.effect];
    if (next.type == EffectType::LevelUp || next.type == EffectType::Merge ||
        next.type == EffectType::ChangeTower) {
      // Earlier effects can remove the last legal target. Only wait if the
      // player can actually choose a tower on the updated map.
      for (int i = 0; i < static_cast<int>(state.slots.size()); ++i) {
        if (CanChooseTower(state, i)) return true;
      }
      continue;
    }
    ApplyEffect(state, next);
  }
  pick = PendingPick{};
  FireJokers(state, {JokerEvent::CardPlayed, &card});
  FinishReward(state);
  return true;
}

bool CanChooseTower(const GameState &state, int slot) {
  const PendingPick &pick = state.pending;
  if (!pick.Active() || slot < 0 || slot >= static_cast<int>(state.slots.size()))
    return false;
  const CardDef *card = state.data.FindCard(pick.cardId);
  if (!card || pick.effect >= static_cast<int>(card->effects.size())) return false;

  const Effect &effect = card->effects[pick.effect];
  const auto &tower = state.slots[slot].tower;
  if (!tower || !tower->def || !MatchesTarget(effect.target, tower->def->id))
    return false;

  if (effect.type == EffectType::LevelUp) return tower->level < kTowerLevels;
  if (effect.type == EffectType::ChangeTower)
    return tower->def->id != effect.to && state.data.FindTower(effect.to);
  if (effect.type != EffectType::Merge) return false;
  if (!pick.slots.empty()) return CanMerge(state, pick.slots.front(), slot);

  // There is no cancel action, so the first tower must have a legal partner.
  for (int other = 0; other < static_cast<int>(state.slots.size()); ++other) {
    if (CanMerge(state, slot, other) &&
        MatchesTarget(effect.target, state.slots[other].tower->def->id))
      return true;
  }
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

bool PickJoker(GameState &state, const CardDef &card) {
  (void)state;
  (void)card;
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
