#include "card_system.hpp"
#include "game_data.hpp"
#include "game_state.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace {

constexpr float kEps = 0.0001f;

bool Near(float a, float b) { return std::fabs(a - b) <= kEps; }

Effect MakeBuff(const std::string &target, BuffStat stat, float value) {
  Effect e;
  e.type = EffectType::Buff;
  e.target = target;
  e.stat = stat;
  e.value = value;
  return e;
}

Effect MakeEffect(EffectType type, const std::string &target, float value,
                  const std::string &to = "") {
  Effect e;
  e.type = type;
  e.target = target;
  e.value = value;
  e.to = to;
  return e;
}

GameData LoadValidData() {
  std::vector<std::string> errors;
  GameData data = LoadGameData("data", errors);
  assert(errors.empty());
  return data;
}

void TestGlobalBuffsAllAndAny() {
  GameData data = LoadValidData();
  const RunDef *run = data.FindRun("default");
  assert(run != nullptr);
  GameState state(data, *run, 1);

  Effect dmgAll = MakeBuff("all", BuffStat::Damage, 1.25f);
  Effect rngAny = MakeBuff("any", BuffStat::Range, 1.5f);
  Effect frAll = MakeBuff("all", BuffStat::FireRate, 1.2f);

  ApplyEffect(state, dmgAll);
  ApplyEffect(state, rngAny);
  ApplyEffect(state, frAll);

  assert(Near(state.globalMods.damage, 1.25f));
  assert(Near(state.globalMods.range, 1.5f));
  assert(Near(state.globalMods.fireRate, 1.2f));
  assert(state.typeMods.empty());

  RevertEffect(state, dmgAll);
  RevertEffect(state, rngAny);
  RevertEffect(state, frAll);

  assert(Near(state.globalMods.damage, 1.0f));
  assert(Near(state.globalMods.range, 1.0f));
  assert(Near(state.globalMods.fireRate, 1.0f));
}

void TestSingleTowerTypeBuff() {
  GameData data = LoadValidData();
  const RunDef *run = data.FindRun("default");
  assert(run != nullptr);
  GameState state(data, *run, 2);

  Effect archerDmg = MakeBuff("archer", BuffStat::Damage, 1.4f);
  Effect archerRange = MakeBuff("archer", BuffStat::Range, 1.15f);
  Effect archerFireRate = MakeBuff("archer", BuffStat::FireRate, 1.2f);

  ApplyEffect(state, archerDmg);
  ApplyEffect(state, archerRange);
  ApplyEffect(state, archerFireRate);

  assert(Near(state.globalMods.damage, 1.0f));
  assert(Near(state.globalMods.range, 1.0f));
  assert(Near(state.globalMods.fireRate, 1.0f));
  assert(state.typeMods.size() == 1);
  assert(state.typeMods.count("cannon") == 0);
  assert(Near(state.typeMods["archer"].damage, 1.4f));
  assert(Near(state.typeMods["archer"].range, 1.15f));
  assert(Near(state.typeMods["archer"].fireRate, 1.2f));

  RevertEffect(state, archerDmg);
  RevertEffect(state, archerRange);
  RevertEffect(state, archerFireRate);

  assert(Near(state.typeMods["archer"].damage, 1.0f));
  assert(Near(state.typeMods["archer"].range, 1.0f));
  assert(Near(state.typeMods["archer"].fireRate, 1.0f));
}

void TestCoinMultApplyAndRevert() {
  GameData data = LoadValidData();
  const RunDef *run = data.FindRun("default");
  assert(run != nullptr);
  GameState state(data, *run, 3);

  Effect coinBuff = MakeEffect(EffectType::CoinMult, "", 1.5f);
  ApplyEffect(state, coinBuff);
  assert(Near(state.coinMult, 1.5f));

  RevertEffect(state, coinBuff);
  assert(Near(state.coinMult, 1.0f));
}

void TestStackingMultiplies() {
  GameData data = LoadValidData();
  const RunDef *run = data.FindRun("default");
  assert(run != nullptr);
  GameState state(data, *run, 4);

  Effect frBuff = MakeBuff("all", BuffStat::FireRate, 1.3f);
  ApplyEffect(state, frBuff);
  ApplyEffect(state, frBuff);
  assert(Near(state.globalMods.fireRate, 1.69f));

  RevertEffect(state, frBuff);
  assert(Near(state.globalMods.fireRate, 1.3f));
  RevertEffect(state, frBuff);
  assert(Near(state.globalMods.fireRate, 1.0f));
}

void TestNonInstantEffectsDoNothing() {
  GameData data = LoadValidData();
  const RunDef *run = data.FindRun("default");
  assert(run != nullptr);
  GameState state(data, *run, 5);

  const int initialCoins = state.coins;
  const std::vector<Effect> ignored = {
      MakeEffect(EffectType::LevelUp, "any", 2.0f),
      MakeEffect(EffectType::Merge, "any", 2.0f),
      MakeEffect(EffectType::ChangeTower, "archer", 2.0f, "cannon"),
      MakeEffect(EffectType::Coins, "", 25.0f),
  };

  for (const Effect &e : ignored) {
    ApplyEffect(state, e);
    RevertEffect(state, e);
  }

  assert(Near(state.globalMods.damage, 1.0f));
  assert(Near(state.globalMods.range, 1.0f));
  assert(Near(state.globalMods.fireRate, 1.0f));
  assert(state.typeMods.empty());
  assert(Near(state.coinMult, 1.0f));
  assert(state.coins == initialCoins);
}

}  // namespace

int main() {
  TestGlobalBuffsAllAndAny();
  TestSingleTowerTypeBuff();
  TestCoinMultApplyAndRevert();
  TestStackingMultiplies();
  TestNonInstantEffectsDoNothing();
  std::cout << "effect_test: all tests passed!\n";
  return 0;
}
