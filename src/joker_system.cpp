#include "joker_system.hpp"

#include <cmath>

#include "card_system.hpp" // ApplyEffect

namespace {

// The name trigger.effect uses for an effect type (same names as the JSON).
std::string EffectName(EffectType type) {
  switch (type) {
  case EffectType::Buff:
    return "buff";
  case EffectType::LevelUp:
    return "level_up";
  case EffectType::Merge:
    return "merge";
  case EffectType::ChangeTower:
    return "change_tower";
  case EffectType::CoinMult:
    return "coin_mult";
  case EffectType::Coins:
    return "coins";
  }
  return "";
}

// "all" and "any" both mean every tower type, as in ApplyEffect.
bool IsEveryTower(const std::string &target) {
  return target == "all" || target == "any";
}

// Different effects of the card may satisfy the two filters.
bool MatchesFilters(const JokerTrigger &trigger, const CardDef &card) {
  bool effectOk = trigger.effect.empty();
  bool towerOk = trigger.tower.empty();
  for (const Effect &e : card.effects) {
    if (EffectName(e.type) == trigger.effect)
      effectOk = true;
    if (e.target == trigger.tower || IsEveryTower(e.target))
      towerOk = true;
  }
  return effectOk && towerOk;
}

void RepeatCard(GameState &state, const CardDef &card, int times) {
  for (int i = 0; i < times; ++i)
    for (const Effect &e : card.effects)
      if (e.type == EffectType::Buff || e.type == EffectType::CoinMult)
        ApplyEffect(state, e);
}

// Like ApplyEffect for a buff, but into the mods that end with the wave.
void ApplyWaveBuff(GameState &state, const Effect &buff) {
  StatMods &mods = IsEveryTower(buff.target) ? state.waveGlobalMods
                                             : state.waveTypeMods[buff.target];
  switch (buff.stat) {
  case BuffStat::Damage:
    mods.damage *= buff.value;
    break;
  case BuffStat::Range:
    mods.range *= buff.value;
    break;
  case BuffStat::FireRate:
    mods.fireRate *= buff.value;
    break;
  }
}

} // namespace

void FireJokers(GameState &state, const JokerContext &ctx) {
  // Passive jokers have the event None too, so None must never fire anything.
  if (ctx.event == JokerEvent::None)
    return;

  for (const HeldJoker &held : state.jokers) {
    const CardDef *joker = state.data.FindCard(held.id);
    if (!joker || joker->trigger.on != ctx.event)
      continue;

    if (ctx.event == JokerEvent::CardPlayed) {
      if (!ctx.card || !MatchesFilters(joker->trigger, *ctx.card))
        continue;
      RepeatCard(state, *ctx.card, joker->retrigger);
    }

    for (const Effect &e : joker->effects) {
      if (e.type == EffectType::Coins)
        state.coins += static_cast<int>(std::lround(e.value));
      else if (e.type == EffectType::Buff && ctx.event == JokerEvent::WaveStart)
        ApplyWaveBuff(state, e);
    }
  }
}

void ClearWaveMods(GameState &state) {
  state.waveGlobalMods = StatMods{};
  state.waveTypeMods.clear();
}
