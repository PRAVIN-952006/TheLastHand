#include "card_system.hpp"

#include <cstdlib>
#include <iostream>

// Keep checks (including the commands under test) active in Release builds.
#define CHECK(expr)                                                          \
  do {                                                                       \
    if (!(expr)) {                                                           \
      std::cerr << "Line " << __LINE__ << ": " #expr " failed\n";            \
      std::exit(1);                                                          \
    }                                                                        \
  } while (false)

namespace {

constexpr unsigned kSeed = 42;

// Copy the effect before adding test cards, which can reallocate data.cards.
Effect ReadEffect(const GameData &data, const char *id, EffectType type) {
  const auto *card = data.FindCard(id);
  CHECK(card && card->effects.size() == 1);
  CHECK(card->effects.front().type == type);
  return card->effects.front();
}

struct TestValues {
  const TowerDef *archer;
  const TowerDef *cannon;
  float fireRate;
  float coinMult;
};

void TestInstantEffects(const GameData &data, const RunDef &run, const TestValues &values) {
  GameState state(data, run, kSeed);
  const float initialRate = state.globalMods.fireRate;
  const float initialCoins = state.coinMult;
  state.phase = Phase::WaveReward;
  state.offered = {"drill_any", "battle_cry"};
  CHECK(PickCard(state, 1));
  CHECK(!state.pending.Active());
  CHECK(state.globalMods.fireRate == initialRate * values.fireRate);

  state.phase = Phase::LevelReward;
  state.offered = {"test_coins"};
  CHECK(PickCard(state, 0));
  CHECK(!state.pending.Active());
  CHECK(state.coinMult == initialCoins * values.coinMult);
}

void TestChoices(const GameData &data, const RunDef &run, const TestValues &values) {
  GameState state(data, run, kSeed);
  const auto [archer, cannon, fireRate, coinMult] = values;
  const float initialRate = state.globalMods.fireRate;
  const float initialCoins = state.coinMult;
  const float expectedRate = initialRate * fireRate;
  const float expectedCoins = initialCoins * coinMult;
  state.slots = {{{}, Tower{archer, 1}}, {{}, Tower{cannon, 1}},
                 {{}, Tower{archer, kTowerLevels}}, {}};
  const float initialBonus = 1.25f;
  state.slots[2].tower->bonus.damage = initialBonus;
  state.slots[2].tower->cooldown = 0.5f;
  state.offered = {"test_sequence"};
  const auto rng = state.rng;
  CHECK(!PickCard(state, 0)); // Ready
  state.phase = Phase::WaveReward;
  CHECK(!PickCard(state, -1));
  CHECK(!PickCard(state, 1));
  state.pendingJoker = "joker_gold_rush";
  CHECK(!PickCard(state, 0));
  CHECK(state.pendingJoker == "joker_gold_rush");
  state.pendingJoker.clear();
  CHECK(!CanChooseTower(state, 0));
  CHECK(!ChooseTower(state, 0));
  CHECK(!state.pending.Active() && state.globalMods.fireRate == initialRate);
  CHECK(state.phase == Phase::WaveReward && state.offered.size() == 1);

  CHECK(PickCard(state, 0));
  CHECK(state.pending.cardId == "test_sequence" && state.pending.effect == 1);
  CHECK(state.globalMods.fireRate == expectedRate && state.coinMult == initialCoins);
  CHECK(!PickCard(state, 0));
  for (int invalid : {-1, 1, 2, 3, 4}) {
    CHECK(!CanChooseTower(state, invalid));
    CHECK(!ChooseTower(state, invalid));
  }
  CHECK(CanChooseTower(state, 0));
  CHECK(state.pending.effect == 1 && state.pending.slots.empty());
  CHECK(state.slots[0].tower->level == 1 && state.slots[1].tower->def == cannon);
  CHECK(state.slots[2].tower->level == kTowerLevels && !state.slots[3].tower);
  CHECK(state.rng == rng && state.coinMult == initialCoins);

  CHECK(ChooseTower(state, 0));
  CHECK(state.slots[0].tower->level == 2);
  CHECK(state.pending.effect == 3 && state.pending.slots.empty());
  CHECK(state.globalMods.fireRate == expectedRate && state.coinMult == expectedCoins);
  CHECK(!CanChooseTower(state, 1)); // Already a cannon.
  CHECK(CanChooseTower(state, 0));
  CHECK(CanChooseTower(state, 2)); // Changing type does not raise the level.
  CHECK(ChooseTower(state, 2));
  CHECK(state.slots[2].tower->def == cannon);
  CHECK(state.slots[2].tower->level == kTowerLevels);
  CHECK(state.slots[2].tower->bonus.damage == initialBonus);
  CHECK(state.slots[2].tower->cooldown == 0.0f);
  CHECK(state.slots[0].tower->def == archer && state.slots[0].tower->level == 2);
  CHECK(state.globalMods.fireRate == expectedRate && state.coinMult == expectedCoins);
  CHECK(!state.pending.Active() && state.pending.slots.empty());
  CHECK(!ChooseTower(state, 0));
}

void TestFollowUpEffects(const GameData &data, const RunDef &run, const TestValues &values) {
  const auto *archer = values.archer;
  GameState state(data, run, kSeed);
  const float expectedRate = state.globalMods.fireRate * values.fireRate;
  state.phase = Phase::WaveReward;
  state.slots = {{{}, Tower{archer, kTowerLevels - 1}}};
  state.offered = {"test_double_upgrade"};
  CHECK(PickCard(state, 0));
  CHECK(ChooseTower(state, 0));
  CHECK(state.slots[0].tower->level == kTowerLevels);
  CHECK(!state.pending.Active() && state.pending.slots.empty());
  CHECK(!ChooseTower(state, 0));

  // The same second upgrade must still wait if another tower can take it.
  state.phase = Phase::WaveReward;
  state.slots = {{{}, Tower{archer, kTowerLevels - 1}}, {{}, Tower{archer, 1}}};
  state.offered = {"test_double_upgrade"};
  CHECK(PickCard(state, 0) && ChooseTower(state, 0));
  CHECK(state.pending.effect == 1 && state.pending.slots.empty());
  CHECK(!CanChooseTower(state, 0) && CanChooseTower(state, 1));
  CHECK(ChooseTower(state, 1));
  CHECK(state.slots[1].tower->level == 2 && !state.pending.Active());

  // A merge consumes the only pair. Continue past the impossible second
  // merge, apply the buff once, and wait for the final type change.
  state.phase = Phase::WaveReward;
  state.slots = {{{}, Tower{archer, 1}}, {{}, Tower{archer, 1}}};
  state.offered = {"test_merge_sequence"};
  CHECK(PickCard(state, 0) && ChooseTower(state, 0) && ChooseTower(state, 1));
  CHECK(!state.slots[1].tower && state.slots[0].tower->level == 2);
  CHECK(state.pending.effect == 3 && state.pending.slots.empty());
  CHECK(state.globalMods.fireRate == expectedRate);
  CHECK(ChooseTower(state, 0));
  CHECK(!state.pending.Active() && state.globalMods.fireRate == expectedRate);
  CHECK(state.slots[0].tower->def == values.cannon);
}

void TestMerge(const GameData &data, const RunDef &run, const TowerDef *archer) {
  GameState state(data, run, kSeed);
  state.slots = {{{}, Tower{archer, 1}}, {{}, Tower{archer, 1}},
                 {{}, Tower{archer, 2}}, {{}, Tower{archer, kTowerLevels}},
                 {{}, Tower{archer, kTowerLevels}}};
  state.phase = Phase::WaveReward;
  state.offered = {"merge_basic"};
  const auto rng = state.rng;
  CHECK(PickCard(state, 0));
  CHECK(state.pending.effect == 0 && state.pending.slots.empty());
  CHECK(!ChooseTower(state, -1));
  CHECK(!CanChooseTower(state, 2)); // No partner at level two.
  CHECK(!CanChooseTower(state, 3)); // Even a matching max-level pair cannot merge.
  CHECK(CanChooseTower(state, 1) && ChooseTower(state, 1));
  CHECK(!CanChooseTower(state, 1) && !ChooseTower(state, 1));
  CHECK(!CanChooseTower(state, 2) && !ChooseTower(state, 2));
  CHECK(state.pending.slots == std::vector<int>{1});
  CHECK(state.slots[0].tower->level == 1 && state.slots[1].tower->level == 1);
  CHECK(state.rng == rng);
  CHECK(CanChooseTower(state, 0) && ChooseTower(state, 0));
  CHECK(!state.slots[0].tower && state.slots[1].tower->level == 2);
  CHECK(state.slots[2].tower->level == 2);
  CHECK(!state.pending.Active() && state.pending.slots.empty());
}

void TestWavePool(const GameData &data, const RunDef &run) {
  const auto cards = data.CardsInPool(kPoolWave);
  CHECK(!cards.empty());
  for (const CardDef *card : cards) {
    GameState state(data, run, kSeed);
    state.slots.clear();
    for (const auto &type : data.towers) {
      for (int i = 0; i < 2 * kMaxCardEffects; ++i)
        state.slots.push_back(Slot{{}, Tower{&type, 1}});
    }
    state.phase = Phase::WaveReward;
    state.offered = {card->id};
    CHECK(PickCard(state, 0));
    int choices = 0;
    while (state.pending.Active()) {
      CHECK(++choices <= 2 * kMaxCardEffects);
      int slot = 0;
      while (slot < static_cast<int>(state.slots.size()) && !CanChooseTower(state, slot))
        ++slot;
      CHECK(ChooseTower(state, slot));
    }
    CHECK(state.pending.slots.empty());
  }
  std::cout << "Resolved " << cards.size() << " wave cards\n";
}

} // namespace

int main() {
  std::vector<std::string> errors;
  GameData data = LoadGameData("data", errors);
  for (const auto &error : errors) std::cerr << error << '\n';
  CHECK(errors.empty());
  const auto *run = data.FindRun("default");
  CHECK(run);
  TestWavePool(data, *run);

  const Effect buff = ReadEffect(data, "battle_cry", EffectType::Buff);
  const Effect coins = ReadEffect(data, "joker_gold_rush", EffectType::CoinMult);
  const Effect level = ReadEffect(data, "drill_any", EffectType::LevelUp);
  const Effect change = ReadEffect(data, "to_cannon", EffectType::ChangeTower);
  const Effect merge = ReadEffect(data, "merge_basic", EffectType::Merge);
  const TestValues values{data.FindTower("archer"), data.FindTower("cannon"),
                          buff.value, coins.value};
  CHECK(values.archer && values.cannon);
  CHECK(buff.stat == BuffStat::FireRate && change.to == values.cannon->id);
  Effect levelArcher = level;
  levelArcher.target = values.archer->id;

  // Exercise the joker's coin multiplier and compound effects as wave cards.
  auto addWaveCard = [&](const char *id, const std::vector<Effect> &effects) {
    CardDef card;
    card.id = id;
    card.pool = kPoolWave;
    card.effects = effects;
    data.cards.push_back(card);
  };
  addWaveCard("test_coins", {coins});
  addWaveCard("test_sequence", {buff, levelArcher, coins, change});
  addWaveCard("test_double_upgrade", {level, levelArcher});
  addWaveCard("test_merge_sequence", {merge, merge, buff, change});

  TestInstantEffects(data, *run, values);
  TestFollowUpEffects(data, *run, values);
  TestChoices(data, *run, values);
  TestMerge(data, *run, values.archer);
  return 0;
}
