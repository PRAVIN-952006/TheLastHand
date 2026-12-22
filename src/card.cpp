#include "card.hpp"

#include <cmath>

#include "common.hpp"
#include "json_util.hpp"

using json = nlohmann::json;

static EffectType ParseType(const std::string &s, const std::string &file) {
  if (s == "buff")
    return EffectType::Buff;
  if (s == "level_up")
    return EffectType::LevelUp;
  if (s == "merge")
    return EffectType::Merge;
  if (s == "change_tower")
    return EffectType::ChangeTower;
  if (s == "coin_mult")
    return EffectType::CoinMult;
  if (s == "coins")
    return EffectType::Coins;
  throw std::runtime_error(
      file + ": unknown effect type '" + s +
      "' (use buff, level_up, merge, change_tower, coin_mult or coins)");
}

static BuffStat ParseStat(const std::string &s, const std::string &file) {
  if (s == "damage")
    return BuffStat::Damage;
  if (s == "range")
    return BuffStat::Range;
  if (s == "fire_rate")
    return BuffStat::FireRate;
  throw std::runtime_error(file + ": unknown stat '" + s +
                           "' (use damage, range or fire_rate)");
}

static JokerEvent ParseJokerEvent(const std::string &s,
                                  const std::string &file) {
  if (s == "card_played")
    return JokerEvent::CardPlayed;
  if (s == "wave_start")
    return JokerEvent::WaveStart;
  if (s == "wave_cleared")
    return JokerEvent::WaveCleared;
  throw std::runtime_error(
      file + ": unknown trigger.on '" + s +
      "' (use card_played, wave_start or wave_cleared)");
}

static bool IsValidTriggerEffectFilter(const std::string &s) {
  return s == "buff" || s == "level_up" || s == "merge" ||
         s == "change_tower" || s == "coin_mult";
}

CardDef LoadCardFile(const std::string &file) {
  json j = ReadJsonFile(file);
  CardDef d;
  d.file = file;
  d.id = Require<std::string>(j, "id", file);
  d.name = GetOr<std::string>(j, "name", d.id, file);
  d.description = GetOr<std::string>(j, "description", "", file);
  d.author = GetOr<std::string>(j, "author", "unknown", file);
  d.pool = GetOr<std::string>(j, "pool", d.pool, file);
  d.weight = GetOr<int>(j, "weight", 1, file);

  if (j.contains("trigger")) {
    const auto &t = j["trigger"];
    if (!t.is_object())
      throw std::runtime_error(
          file +
          ": 'trigger' must be an object (with 'on', and optional 'effect' and "
          "'tower')");
    if (!t.contains("on") || !t["on"].is_string())
      throw std::runtime_error(
          file +
          ": trigger missing required field 'on' (use card_played, wave_start "
          "or wave_cleared)");
    d.trigger.on = ParseJokerEvent(t["on"].get<std::string>(), file);
    d.trigger.effect = GetOr<std::string>(t, "effect", "", file);
    d.trigger.tower = GetOr<std::string>(t, "tower", "", file);
  }

  if (j.contains("retrigger")) {
    const auto &r = j["retrigger"];
    if (!r.is_number_integer())
      throw std::runtime_error(
          file + ": 'retrigger' must be a whole number from 0 to " +
          std::to_string(kMaxRetrigger));
    d.retrigger = r.get<int>();
  }

  if (j.contains("effects")) {
    if (!j["effects"].is_array())
      throw std::runtime_error(file + ": 'effects' must be a list");
    for (const auto &e : j["effects"]) {
      Effect fx;
      fx.type = ParseType(Require<std::string>(e, "type", file), file);
      switch (fx.type) {
      case EffectType::Buff:
        fx.target = Require<std::string>(e, "target", file);
        fx.stat = ParseStat(Require<std::string>(e, "stat", file), file);
        fx.value = Require<float>(e, "value", file);
        break;
      case EffectType::LevelUp:
        fx.target = Require<std::string>(e, "target", file);
        break;
      case EffectType::Merge:
        fx.target = Require<std::string>(e, "target", file);
        fx.bonusChance = Require<float>(e, "bonus_chance", file);
        fx.bonusStat =
            ParseStat(Require<std::string>(e, "bonus_stat", file), file);
        fx.bonusValue = Require<float>(e, "bonus_value", file);
        break;
      case EffectType::ChangeTower:
        fx.target = Require<std::string>(e, "target", file);
        fx.to = Require<std::string>(e, "to", file);
        break;
      case EffectType::CoinMult:
        fx.value = Require<float>(e, "value", file);
        break;
      case EffectType::Coins:
        if (!e.is_object() || !e.contains("value"))
          throw std::runtime_error(
              file + ": coins effect missing required field 'value' (a whole "
                     "number from 1 to " +
              std::to_string(kMaxJokerCoins) + ")");
        if (!e["value"].is_number_integer())
          throw std::runtime_error(
              file + ": coins 'value' must be a whole number from 1 to " +
              std::to_string(kMaxJokerCoins));
        fx.value = static_cast<float>(e["value"].get<int>());
        break;
      }
      d.effects.push_back(fx);
    }
  } else if (d.trigger.on != JokerEvent::CardPlayed) {
    throw std::runtime_error(file +
                             ": missing required field 'effects' (a list)");
  }
  return d;
}

std::vector<CardDef> LoadAllCards(const std::string &dir,
                                  std::vector<std::string> &errors) {
  return LoadAllFrom<CardDef>(dir, errors, LoadCardFile);
}

static void ValidateOne(const CardDef &d, std::vector<std::string> &err) {
  auto add = [&](const std::string &msg) {
    err.push_back(d.file + ": " + msg);
  };

  if (!IsValidId(d.id))
    add("id must be 1-32 characters using only a-z, 0-9, '_' and '-' (got '" +
        d.id + "')");
  if (d.name.empty())
    add("name must not be empty");
  if (d.weight < 1 || d.weight > kMaxCardWeight)
    add("weight must be 1-" + std::to_string(kMaxCardWeight));
  if (d.effects.size() > static_cast<size_t>(kMaxCardEffects))
    add("cannot have more than " + std::to_string(kMaxCardEffects) +
        " effects (has " + std::to_string(d.effects.size()) + ")");
  if (d.pool != kPoolWave && d.pool != kPoolLevelEnd)
    add(std::string("pool must be \"") + kPoolWave + "\" or \"" +
        kPoolLevelEnd + "\"");

  for (size_t i = 0; i < d.effects.size(); ++i) {
    const Effect &e = d.effects[i];
    std::string where = "effect " + std::to_string(i + 1) + ": ";
    if (e.type != EffectType::CoinMult && e.type != EffectType::Coins &&
        e.target.empty())
      add(where + "target must not be empty");
    if (e.type != EffectType::Buff && e.target == "all")
      add(where + "only buff effects may target \"all\" (use \"any\")");
    if (e.type == EffectType::Buff && e.target == "any")
      add(where + "a buff targets a tower id or \"all\", not \"any\"");
    if ((e.type == EffectType::Buff || e.type == EffectType::CoinMult) &&
        (e.value < kMinBuffValue || e.value > kMaxBuffValue))
      add(where + "value must be 0.1-5 (1.25 means +25%)");
    if (e.type == EffectType::Coins &&
        (e.value < 1.0f || e.value > static_cast<float>(kMaxJokerCoins) ||
         std::floor(e.value) != e.value))
      add(where + "coins value must be a whole number from 1 to " +
          std::to_string(kMaxJokerCoins));
    if (e.type == EffectType::Merge) {
      if (e.bonusChance < 0.0f || e.bonusChance > 1.0f)
        add(where + "bonus_chance must be 0-1");
      if (e.bonusValue < kMinBuffValue || e.bonusValue > kMaxBuffValue)
        add(where + "bonus_value must be 0.1-5");
    }
    if (e.type == EffectType::ChangeTower && !IsValidId(e.to))
      add(where + "'to' must be a tower id");
  }

  if (d.pool != kPoolLevelEnd) {
    if (d.effects.empty())
      add("needs 1-" + std::to_string(kMaxCardEffects) + " effects (has 0)");
    if (d.trigger.on != JokerEvent::None || !d.trigger.effect.empty() ||
        !d.trigger.tower.empty())
      add("trigger is only allowed on \"" + std::string(kPoolLevelEnd) +
          "\" cards (jokers), not \"" + d.pool + "\" cards");
    if (d.retrigger != 0)
      add("retrigger is only allowed on \"" + std::string(kPoolLevelEnd) +
          "\" cards (jokers), not \"" + d.pool + "\" cards");
    for (size_t i = 0; i < d.effects.size(); ++i) {
      if (d.effects[i].type == EffectType::Coins)
        add("effect " + std::to_string(i + 1) +
            ": coins effect is only allowed on \"" +
            std::string(kPoolLevelEnd) + "\" cards (jokers), not \"" + d.pool +
            "\" cards");
    }
    return;
  }

  // Joker (level_end) rules.
  if (d.retrigger < 0 || d.retrigger > kMaxRetrigger)
    add("retrigger must be a whole number from 0 to " +
        std::to_string(kMaxRetrigger) + " (got " +
        std::to_string(d.retrigger) + ")");
  if (d.retrigger != 0 && d.trigger.on != JokerEvent::CardPlayed)
    add("retrigger is only allowed on \"card_played\" jokers");

  if (!d.trigger.effect.empty()) {
    if (d.trigger.on != JokerEvent::CardPlayed)
      add("trigger.effect filter is only allowed on \"card_played\" jokers");
    else if (!IsValidTriggerEffectFilter(d.trigger.effect))
      add("trigger.effect '" + d.trigger.effect +
          "' is not valid (use buff, level_up, merge, change_tower or "
          "coin_mult)");
  }

  if (!d.trigger.tower.empty()) {
    if (d.trigger.on != JokerEvent::CardPlayed)
      add("trigger.tower filter is only allowed on \"card_played\" jokers");
    else if (!IsValidId(d.trigger.tower))
      add("trigger.tower must be a valid tower id (got '" + d.trigger.tower +
          "')");
  }

  switch (d.trigger.on) {
  case JokerEvent::None:
    if (d.effects.empty())
      add("passive jokers need at least 1 effect (use buff or coin_mult)");
    for (size_t i = 0; i < d.effects.size(); ++i) {
      EffectType t = d.effects[i].type;
      if (t != EffectType::Buff && t != EffectType::CoinMult)
        add("effect " + std::to_string(i + 1) +
            ": passive jokers only allow buff and coin_mult effects");
    }
    break;

  case JokerEvent::WaveStart:
    if (d.effects.empty())
      add("wave_start jokers need at least 1 effect (use buff or coins)");
    for (size_t i = 0; i < d.effects.size(); ++i) {
      EffectType t = d.effects[i].type;
      if (t != EffectType::Buff && t != EffectType::Coins)
        add("effect " + std::to_string(i + 1) +
            ": wave_start jokers only allow buff and coins effects");
    }
    break;

  case JokerEvent::WaveCleared:
    if (d.effects.empty())
      add("wave_cleared jokers need at least 1 coins effect");
    for (size_t i = 0; i < d.effects.size(); ++i) {
      if (d.effects[i].type != EffectType::Coins)
        add("effect " + std::to_string(i + 1) +
            ": wave_cleared jokers only allow coins effects");
    }
    break;

  case JokerEvent::CardPlayed: {
    bool hasCoins = false;
    for (size_t i = 0; i < d.effects.size(); ++i) {
      if (d.effects[i].type == EffectType::Coins)
        hasCoins = true;
      else
        add("effect " + std::to_string(i + 1) +
            ": card_played jokers only allow coins effects (and/or retrigger "
            "1-" +
            std::to_string(kMaxRetrigger) + ")");
    }
    bool hasValidRetrigger =
        (d.retrigger >= 1 && d.retrigger <= kMaxRetrigger);
    if (!hasCoins && !hasValidRetrigger)
      add("card_played jokers need retrigger (1-" +
          std::to_string(kMaxRetrigger) + ") and/or a coins effect");
    break;
  }
  }
}

std::vector<std::string> ValidateCards(const std::vector<CardDef> &defs,
                                       std::vector<CardDef> *valid) {
  return ValidateSet(defs, "card", ValidateOne, valid);
}
