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

void TestInstantEffects(const GameData &data, const RunDef &run) {
  GameState state(data, run, 42);
  state.phase = Phase::WaveReward;
  state.offered = {"drill_any", "battle_cry"};
  CHECK(PickCard(state, 1));
  CHECK(!state.pending.Active());
  CHECK(state.globalMods.fireRate == 1.1f);

  state.phase = Phase::LevelReward;
  state.offered = {"test_coins"};
  CHECK(PickCard(state, 0));
  CHECK(!state.pending.Active());
  CHECK(state.coinMult == 1.5f);
}

void TestChoices(const GameData &data, const RunDef &run) {
  GameState state(data, run, 42);
  const auto *archer = data.FindTower("archer");
  const auto *cannon = data.FindTower("cannon");
  CHECK(archer && cannon);
  state.slots = {{{}, Tower{archer, 1}}, {{}, Tower{cannon, 1}},
                 {{}, Tower{archer, kTowerLevels}}, {}};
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
  CHECK(!state.pending.Active() && state.globalMods.fireRate == 1.0f);
  CHECK(state.phase == Phase::WaveReward && state.offered.size() == 1);

  CHECK(PickCard(state, 0));
  CHECK(state.pending.cardId == "test_sequence" && state.pending.effect == 1);
  CHECK(state.globalMods.fireRate == 1.1f && state.coinMult == 1.0f);
  CHECK(!PickCard(state, 0));
  for (int invalid : {-1, 1, 2, 3, 4}) {
    CHECK(!CanChooseTower(state, invalid));
    CHECK(!ChooseTower(state, invalid));
  }
  CHECK(CanChooseTower(state, 0));
  CHECK(state.pending.effect == 1 && state.pending.slots.empty());
  CHECK(state.slots[0].tower->level == 1 && state.slots[1].tower->def == cannon);
  CHECK(state.slots[2].tower->level == kTowerLevels && !state.slots[3].tower);
  CHECK(state.rng == rng && state.coinMult == 1.0f);

  CHECK(ChooseTower(state, 0));
  CHECK(state.slots[0].tower->level == 2);
  CHECK(state.pending.effect == 3 && state.pending.slots.empty());
  CHECK(state.globalMods.fireRate == 1.1f && state.coinMult == 1.5f);
  CHECK(!CanChooseTower(state, 1)); // Already a cannon.
  CHECK(!CanChooseTower(state, 2)); // Max level.
  CHECK(CanChooseTower(state, 0));
  CHECK(ChooseTower(state, 0));
  CHECK(state.slots[0].tower->def == cannon && state.slots[0].tower->level == 2);
  CHECK(state.globalMods.fireRate == 1.1f && state.coinMult == 1.5f);
  CHECK(!state.pending.Active() && state.pending.slots.empty());
  CHECK(!ChooseTower(state, 0));
}

void TestMerge(const GameData &data, const RunDef &run) {
  GameState state(data, run, 42);
  const auto *archer = data.FindTower("archer");
  state.slots = {{{}, Tower{archer, 1}}, {{}, Tower{archer, 1}},
                 {{}, Tower{archer, 2}}};
  state.phase = Phase::WaveReward;
  state.offered = {"merge_basic"};
  const auto rng = state.rng;
  CHECK(PickCard(state, 0));
  CHECK(state.pending.effect == 0 && state.pending.slots.empty());
  CHECK(!ChooseTower(state, -1));
  CHECK(!CanChooseTower(state, 2)); // No partner at level two.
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
    GameState state(data, run, 42);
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

  // The shipped coin multiplier is on a joker. Exercise it as a wave effect
  // without changing the data files or depending on the joker implementation.
  CardDef coins = *data.FindCard("joker_gold_rush");
  coins.id = "test_coins";
  coins.pool = kPoolWave;
  CardDef sequence = *data.FindCard("battle_cry");
  sequence.id = "test_sequence";
  Effect level = data.FindCard("drill_any")->effects.front();
  level.target = "archer";
  sequence.effects.push_back(level);
  sequence.effects.push_back(coins.effects.front());
  sequence.effects.push_back(data.FindCard("to_cannon")->effects.front());
  data.cards.push_back(coins);
  data.cards.push_back(sequence);
  TestInstantEffects(data, *run);
  TestChoices(data, *run);
  TestMerge(data, *run);
  return 0;
}
