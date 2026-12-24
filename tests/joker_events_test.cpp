#include "card_system.hpp"
#include "joker_system.hpp"
#include "tower_system.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

void Check(bool passed, const char *name) {
  if (!passed)
    throw std::runtime_error(name);
  std::cout << "[PASS] " << name << '\n';
}

bool Near(float a, float b) { return std::fabs(a - b) < 0.001f; }

bool Mods(const StatMods &m, float damage, float range, float fireRate) {
  return Near(m.damage, damage) && Near(m.range, range) &&
         Near(m.fireRate, fireRate);
}

Effect Make(EffectType type, const std::string &target, float value,
            BuffStat stat = BuffStat::Damage) {
  Effect e;
  e.type = type;
  e.target = target;
  e.value = value;
  e.stat = stat;
  return e;
}

Effect Buff(const std::string &target, float value,
            BuffStat stat = BuffStat::Damage) {
  return Make(EffectType::Buff, target, value, stat);
}

Effect Coins(float value) { return Make(EffectType::Coins, "", value); }

CardDef Played(std::vector<Effect> effects) {
  CardDef c;
  c.id = "played";
  c.effects = std::move(effects);
  return c;
}

CardDef Joker(const std::string &id, JokerEvent on, std::vector<Effect> effects,
              int retrigger = 0, const std::string &effect = "",
              const std::string &tower = "") {
  CardDef c;
  c.id = id;
  c.pool = kPoolLevelEnd;
  c.trigger = {on, effect, tower};
  c.retrigger = retrigger;
  c.effects = std::move(effects);
  return c;
}

// A small map with an archer and a frost tower (all stats at their defaults).
GameData TestData(const std::vector<CardDef> &jokers) {
  GameData data;
  for (const char *id : {"archer", "frost"}) {
    TowerDef tower;
    tower.id = id;
    tower.levels.resize(kTowerLevels);
    data.towers.push_back(tower);
  }
  LevelDef level;
  level.id = "test";
  level.path = {{0, 0}, {100, 0}};
  level.slots = {{{0, 80}, "archer"}, {{80, 80}, "frost"}};
  data.levels.push_back(level);
  data.cards = jokers;
  return data;
}

RunDef TestRun() {
  RunDef run;
  run.levels = {"test"};
  return run;
}

const RunDef kRun = TestRun();

void Hold(GameState &state, const std::vector<std::string> &ids) {
  for (const std::string &id : ids)
    state.jokers.push_back(HeldJoker{id, 0});
}

// What the card code does: apply the card once, then fire the jokers.
void Play(GameState &state, const CardDef &card) {
  for (const Effect &e : card.effects)
    ApplyEffect(state, e);
  FireJokers(state, {JokerEvent::CardPlayed, &card});
}

void TestRetrigger() {
  const GameData data =
      TestData({Joker("once", JokerEvent::CardPlayed, {}, 1),
                Joker("twice", JokerEvent::CardPlayed, {}, 2)});
  const CardDef card = Played({Buff("frost", 1.2f)});

  GameState one(data, kRun, 1);
  Hold(one, {"once"});
  Play(one, card);
  Check(Near(one.typeMods["frost"].damage, 1.44f),
        "retrigger 1: one extra time");

  GameState two(data, kRun, 1);
  Hold(two, {"twice"});
  Play(two, card);
  Check(Near(two.typeMods["frost"].damage, 1.728f),
        "retrigger 2: two extra times");

  GameState copies(data, kRun, 1);
  Hold(copies, {"once", "once"});
  Play(copies, card);
  Check(Near(copies.typeMods["frost"].damage, 1.728f), "two copies both fire");

  GameState mixed(data, kRun, 1);
  Hold(mixed, {"once"});
  Play(mixed, Played({Make(EffectType::LevelUp, "any", 1.0f), Buff("all", 1.5f),
                      Make(EffectType::CoinMult, "", 2.0f)}));
  Check(mixed.slots[0].tower->level == 1 && mixed.slots[1].tower->level == 1 &&
            !mixed.pending.Active() && Near(mixed.globalMods.damage, 2.25f) &&
            Near(mixed.coinMult, 4.0f),
        "level_up is not repeated, buff and coin_mult are");
}

void TestFilters() {
  const GameData data = TestData(
      {Joker("frost", JokerEvent::CardPlayed, {Coins(1)}, 0, "", "frost"),
       Joker("both", JokerEvent::CardPlayed, {Coins(1)}, 0, "buff", "frost")});
  auto fires = [&](const char *id, std::vector<Effect> effects) {
    GameState state(data, kRun, 1);
    Hold(state, {id});
    Play(state, Played(std::move(effects)));
    return state.coins == 1;
  };
  const Effect mergeAny = Make(EffectType::Merge, "any", 1.0f);
  const Effect levelFrost = Make(EffectType::LevelUp, "frost", 1.0f);
  const Effect coinMult = Make(EffectType::CoinMult, "", 1.5f);

  Check(!fires("frost", {Buff("archer", 1.2f)}), "tower filter: other tower");
  Check(!fires("frost", {coinMult}), "tower filter: effect without a tower");
  Check(fires("frost", {Buff("frost", 1.2f)}), "tower filter: same tower");
  Check(fires("frost", {Buff("all", 1.2f)}), "tower filter: target all");
  Check(fires("frost", {mergeAny}), "tower filter: target any");
  Check(fires("frost", {Buff("archer", 1.2f), levelFrost}),
        "tower filter: any effect of the card counts");
  Check(!fires("both", {Buff("archer", 1.2f)}) && !fires("both", {levelFrost}),
        "both filters must match");
  Check(fires("both", {Buff("archer", 1.2f), levelFrost}),
        "different effects may satisfy the two filters");
}

void TestEffectNames() {
  Effect change = Make(EffectType::ChangeTower, "any", 1.0f);
  change.to = "frost";
  const std::vector<std::pair<std::string, Effect>> names = {
      {"buff", Buff("all", 1.2f)},
      {"level_up", Make(EffectType::LevelUp, "any", 1.0f)},
      {"merge", Make(EffectType::Merge, "any", 1.0f)},
      {"change_tower", change},
      {"coin_mult", Make(EffectType::CoinMult, "", 1.5f)}};

  // One joker per name, each paying a different amount.
  std::vector<CardDef> jokers;
  for (const auto &name : names)
    jokers.push_back(Joker(name.first, JokerEvent::CardPlayed,
                           {Coins(static_cast<float>(jokers.size() + 1))}, 0,
                           name.first));
  const GameData data = TestData(jokers);

  bool ok = true;
  for (size_t i = 0; i < names.size(); ++i) {
    GameState state(data, kRun, 1);
    for (const CardDef &joker : jokers)
      Hold(state, {joker.id});
    Play(state, Played({names[i].second}));
    ok = ok && state.coins == static_cast<int>(i) + 1;
  }
  Check(ok, "effect filter: each name fires only for its own effect");
}

void TestWaveBuffs() {
  const GameData data =
      TestData({Joker("frenzy", JokerEvent::WaveStart,
                      {Buff("archer", 2.0f, BuffStat::FireRate)}),
                Joker("rally", JokerEvent::WaveStart,
                      {Buff("all", 1.5f, BuffStat::Damage),
                       Buff("all", 1.2f, BuffStat::Range)})});
  GameState state(data, kRun, 1);
  const Tower &archer = *state.slots[0].tower;
  const Tower &frost = *state.slots[1].tower;
  const TowerStats base = EffectiveStats(state, archer);
  state.globalMods.damage = 2.0f;
  state.typeMods["archer"].damage = 3.0f;

  Hold(state, {"frenzy", "frenzy", "rally"});
  FireJokers(state, {JokerEvent::WaveStart});
  Check(Mods(state.waveTypeMods["archer"], 1, 1, 4) &&
            Mods(state.waveGlobalMods, 1.5f, 1.2f, 1),
        "wave_start buffs go into the wave mods");
  Check(Mods(state.globalMods, 2, 1, 1) &&
            Mods(state.typeMods["archer"], 3, 1, 1),
        "wave_start leaves the permanent mods alone");

  TowerStats s = EffectiveStats(state, archer);
  Check(Near(s.damage, base.damage * 9) && Near(s.range, base.range * 1.2f) &&
            Near(s.fireRate, base.fireRate * 4),
        "EffectiveStats includes the wave-only buffs");
  Check(Near(EffectiveStats(state, frost).fireRate, base.fireRate),
        "a buff for archers does not reach frost");

  ClearWaveMods(state);
  s = EffectiveStats(state, archer);
  Check(Mods(state.waveGlobalMods, 1, 1, 1) && state.waveTypeMods.empty() &&
            Near(s.damage, base.damage * 6) && Near(s.range, base.range) &&
            Near(s.fireRate, base.fireRate),
        "ClearWaveMods ends only the wave-only buffs");
}

void TestEffectiveStats() {
  const GameData data = TestData({});
  GameState state(data, kRun, 1);
  const Tower &archer = *state.slots[0].tower;
  const TowerStats base = EffectiveStats(state, archer);
  state.waveGlobalMods = {2, 3, 4};
  state.waveTypeMods["archer"] = {5, 6, 7};
  const TowerStats s = EffectiveStats(state, archer);
  Check(Near(s.damage, base.damage * 10) && Near(s.range, base.range * 18) &&
            Near(s.fireRate, base.fireRate * 28),
        "every stat uses both wave mods");
}

void TestCoins() {
  const GameData data =
      TestData({Joker("tip", JokerEvent::CardPlayed, {Coins(3)}),
                Joker("wage", JokerEvent::WaveStart, {Coins(4)}),
                Joker("tithe", JokerEvent::WaveCleared, {Coins(5)})});
  const CardDef card = Played({Buff("all", 1.1f)});
  GameState state(data, kRun, 1);
  state.coinMult = 2.0f; // only multiplies kills
  Hold(state, {"tip", "wage", "tithe", "tithe"});
  FireJokers(state, {JokerEvent::CardPlayed, &card});
  Check(state.coins == 3 && Mods(state.globalMods, 1, 1, 1),
        "card_played gives only its coins");
  FireJokers(state, {JokerEvent::WaveStart});
  Check(state.coins == 7, "wave_start coins");
  FireJokers(state, {JokerEvent::WaveCleared});
  Check(state.coins == 17, "wave_cleared coins, twice for two copies");
}

void TestNothingFires() {
  const GameData data = TestData(
      {Joker("passive", JokerEvent::None,
             {Buff("all", 2.0f), Make(EffectType::CoinMult, "", 2.0f)}),
       Joker("echo", JokerEvent::CardPlayed, {}, 1, "merge"),
       Joker("start", JokerEvent::WaveStart, {Buff("all", 2.0f), Coins(9)})});
  const CardDef card = Played({Buff("all", 1.1f)});
  GameState state(data, kRun, 1);
  Hold(state, {"passive", "echo", "start", "missing"});
  FireJokers(state, {JokerEvent::CardPlayed, &card});
  FireJokers(state, {JokerEvent::WaveCleared});
  FireJokers(state, {});
  FireJokers(state, {JokerEvent::CardPlayed});
  Check(state.coins == 0 && Near(state.coinMult, 1.0f) &&
            Mods(state.globalMods, 1, 1, 1) && state.typeMods.empty() &&
            Mods(state.waveGlobalMods, 1, 1, 1) && state.waveTypeMods.empty(),
        "passive jokers and other events do nothing");
}

} // namespace

int main() {
  try {
    TestRetrigger();
    TestFilters();
    TestEffectNames();
    TestWaveBuffs();
    TestEffectiveStats();
    TestCoins();
    TestNothingFires();
  } catch (const std::exception &error) {
    std::cerr << "[FAIL] " << error.what() << '\n';
    return 1;
  }
  std::cout << "All joker event checks passed.\n";
}
