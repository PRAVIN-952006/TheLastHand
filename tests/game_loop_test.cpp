#include "game.hpp"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

namespace {

constexpr float kDt = 0.05f;
constexpr int kMaxSteps = 20000;

GameData LoadValidData() {
  std::vector<std::string> errors;
  GameData data = LoadGameData("data", errors);
  assert(errors.empty());
  assert(!data.runs.empty());
  return data;
}

TowerDef MakeStrongTowerDef(const TowerDef &base) {
  TowerDef strong = base;
  strong.projectileSpeed = 0.0f;
  for (TowerLevelStats &lvl : strong.levels) {
    lvl.damage = 10000.0f;
    lvl.range = 10000.0f;
    lvl.fireRate = 50.0f;
  }
  return strong;
}

void RunUntilPhaseLeavesWave(GameState &state) {
  int steps = 0;
  while (state.phase == Phase::Wave && steps < kMaxSteps) {
    UpdateGame(state, kDt);
    ++steps;
  }
  assert(steps < kMaxSteps);
}

void TestPressStartOnlyInReady() {
  GameData data = LoadValidData();
  const RunDef &run = data.runs[0];
  GameState state(data, run, 42);

  assert(state.phase == Phase::Ready);

  const Phase nonReadyPhases[] = {Phase::Wave, Phase::WaveReward,
                                  Phase::LevelReward, Phase::Won, Phase::Lost};
  for (Phase p : nonReadyPhases) {
    state.phase = p;
    assert(!PressStart(state));
    assert(state.phase == p);
  }

  state.phase = Phase::Ready;
  assert(PressStart(state));
  assert(state.phase == Phase::Wave);
}

void TestUpdateGameNoOpOutsideWave() {
  GameData data = LoadValidData();
  const RunDef &run = data.runs[0];
  GameState state(data, run, 42);

  const Phase idlePhases[] = {Phase::Ready, Phase::WaveReward,
                              Phase::LevelReward, Phase::Won, Phase::Lost};
  for (Phase p : idlePhases) {
    state.phase = p;
    const int livesBefore = state.lives;
    const int waveBefore = state.wave;
    const float timeBefore = state.spawner.time;
    const size_t enemiesBefore = state.enemies.size();

    UpdateGame(state, kDt);

    assert(state.phase == p);
    assert(state.lives == livesBefore);
    assert(state.wave == waveBefore);
    assert(state.spawner.time == timeBefore);
    assert(state.enemies.size() == enemiesBefore);
  }
}

void TestNoTowersLosesAndClearsWaveMods() {
  GameData data = LoadValidData();
  const RunDef &run = data.runs[0];
  GameState state(data, run, 42);

  for (Slot &slot : state.slots) {
    slot.tower.reset();
  }

  // Set lives equal to the exact enemy count of wave 0 so lives hit 0 on the
  // same frame the wave finishes — verifying lives are checked before wave clear.
  int wave0Enemies = 0;
  for (const auto &g : state.waves->waves[0].groups) {
    wave0Enemies += g.count;
  }
  assert(wave0Enemies > 0);
  state.lives = wave0Enemies;

  state.waveGlobalMods.damage = 2.5f;
  state.waveGlobalMods.range = 1.5f;
  state.waveGlobalMods.fireRate = 2.0f;

  assert(PressStart(state));
  RunUntilPhaseLeavesWave(state);

  assert(state.lives == 0);
  assert(state.phase == Phase::Lost);
  assert(state.waveGlobalMods.damage == 1.0f);
  assert(state.waveGlobalMods.range == 1.0f);
  assert(state.waveGlobalMods.fireRate == 1.0f);
}

void TestWaveClearRewardAndFinishReward() {
  GameData data = LoadValidData();
  const RunDef &run = data.runs[0];
  GameState state(data, run, 42);

  assert(!state.slots.empty() && state.slots[0].tower.has_value());
  TowerDef strong = MakeStrongTowerDef(*state.slots[0].tower->def);
  state.slots[0].tower->def = &strong;

  state.waveGlobalMods.damage = 2.0f;
  state.waveGlobalMods.range = 1.5f;
  state.waveGlobalMods.fireRate = 1.5f;

  assert(PressStart(state));
  RunUntilPhaseLeavesWave(state);

  assert(state.phase == Phase::WaveReward);
  assert(state.wave == 1);
  assert(!state.offered.empty());
  for (const std::string &id : state.offered) {
    const CardDef *card = data.FindCard(id);
    assert(card != nullptr);
    assert(card->pool == kPoolWave);
  }
  assert(state.waveGlobalMods.damage == 1.0f);
  assert(state.waveGlobalMods.range == 1.0f);
  assert(state.waveGlobalMods.fireRate == 1.0f);

  state.pending = PendingPick{state.offered[0], 0, {0}};
  state.pendingJoker = "pending_joker_test";

  FinishReward(state);

  assert(state.phase == Phase::Ready);
  assert(state.offered.empty());
  assert(!state.pending.Active());
  assert(state.pending.cardId.empty());
  assert(state.pendingJoker.empty());
}

void TestLevelEndRewardAdvanceAndWin() {
  GameData data = LoadValidData();
  const RunDef &run = data.runs[0];
  assert(run.levels.size() >= 2);
  GameState state(data, run, 42);

  TowerDef strong = MakeStrongTowerDef(*state.slots[0].tower->def);
  state.slots[0].tower->def = &strong;

  // Clear the last wave of level 0.
  state.wave = state.TotalWaves() - 1;
  assert(PressStart(state));
  RunUntilPhaseLeavesWave(state);

  assert(state.phase == Phase::LevelReward);
  assert(!state.offered.empty());
  for (const std::string &id : state.offered) {
    const CardDef *card = data.FindCard(id);
    assert(card != nullptr);
    assert(card->pool == kPoolLevelEnd);
  }

  // Set persistent run state and modified level state before advancing.
  state.coins = 77;
  state.jokers.push_back(HeldJoker{state.offered[0], 0});
  state.globalMods.damage = 1.75f;
  state.lives = 2;

  FinishReward(state);

  assert(state.levelIndex == 1);
  assert(state.phase == Phase::Ready);
  assert(state.wave == 0);
  // Coins, jokers, and mods are kept across levels.
  assert(state.coins == 77);
  assert(state.jokers.size() == 1);
  assert(state.globalMods.damage == 1.75f);
  // Lives and towers reset on the new level.
  assert(state.lives == state.level->startLives);
  assert(!state.slots.empty() && state.slots[0].tower.has_value());
  assert(state.slots[0].tower->def != &strong);
  assert(state.slots[0].tower->level == 1);

  // Clear the last wave of the final level -> LevelReward -> Won.
  StartLevel(state, static_cast<int>(run.levels.size()) - 1);
  state.slots[0].tower->def = &strong;
  state.wave = state.TotalWaves() - 1;
  assert(PressStart(state));
  RunUntilPhaseLeavesWave(state);
  assert(state.phase == Phase::LevelReward);

  FinishReward(state);
  assert(state.phase == Phase::Won);
  assert(state.offered.empty());
}

void TestEmptyOfferSkipsReward() {
  GameData data = LoadValidData();
  data.cards.clear(); // No cards can be offered in any pool.
  const RunDef &run = data.runs[0];
  GameState state(data, run, 42);

  TowerDef strong = MakeStrongTowerDef(*state.slots[0].tower->def);
  state.slots[0].tower->def = &strong;

  // Wave 0 finishes with nothing to offer -> skips WaveReward straight to Ready.
  assert(PressStart(state));
  RunUntilPhaseLeavesWave(state);
  assert(state.phase == Phase::Ready);
  assert(state.wave == 1);
  assert(state.offered.empty());

  // Last wave of level 0 finishes with nothing to offer -> skips LevelReward
  // straight into level 1.
  state.wave = state.TotalWaves() - 1;
  assert(PressStart(state));
  RunUntilPhaseLeavesWave(state);
  assert(state.levelIndex == 1);
  assert(state.phase == Phase::Ready);
  assert(state.wave == 0);
  assert(state.offered.empty());
}

void TestJokerWaveStartAndWaveCleared() {
  auto makeJokerData = []() {
    GameData data = LoadValidData();

    CardDef onStart;
    onStart.id = "test_joker_wave_start";
    onStart.name = "Test Wave Start";
    onStart.pool = kPoolLevelEnd;
    onStart.trigger.on = JokerEvent::WaveStart;
    Effect startCoins;
    startCoins.type = EffectType::Coins;
    startCoins.value = 15.0f;
    Effect startGlobalBuff;
    startGlobalBuff.type = EffectType::Buff;
    startGlobalBuff.target = "all";
    startGlobalBuff.stat = BuffStat::Damage;
    startGlobalBuff.value = 1.5f;
    Effect startTypeBuff;
    startTypeBuff.type = EffectType::Buff;
    startTypeBuff.target = "archer";
    startTypeBuff.stat = BuffStat::FireRate;
    startTypeBuff.value = 1.25f;
    onStart.effects = {startCoins, startGlobalBuff, startTypeBuff};

    CardDef onClear;
    onClear.id = "test_joker_wave_cleared";
    onClear.name = "Test Wave Cleared";
    onClear.pool = kPoolLevelEnd;
    onClear.trigger.on = JokerEvent::WaveCleared;
    Effect clearCoins;
    clearCoins.type = EffectType::Coins;
    clearCoins.value = 25.0f;
    onClear.effects = {clearCoins};

    data.cards.push_back(onStart);
    data.cards.push_back(onClear);
    return data;
  };

  // Run 1: baseline without jokers (same seed & tower) to isolate enemy kill coins.
  GameData baseData = makeJokerData();
  GameState baseState(baseData, baseData.runs[0], 42);
  TowerDef strongBase = MakeStrongTowerDef(*baseState.slots[0].tower->def);
  baseState.slots[0].tower->def = &strongBase;
  assert(PressStart(baseState));
  RunUntilPhaseLeavesWave(baseState);
  const int killCoins = baseState.coins;

  // Run 2: with WaveStart and WaveCleared jokers equipped.
  GameData data = makeJokerData();
  GameState state(data, data.runs[0], 42);
  TowerDef strong = MakeStrongTowerDef(*state.slots[0].tower->def);
  state.slots[0].tower->def = &strong;
  state.jokers.push_back(HeldJoker{"test_joker_wave_start", 0});
  state.jokers.push_back(HeldJoker{"test_joker_wave_cleared", 0});

  assert(PressStart(state));
  assert(state.coins == 15);
  assert(state.waveGlobalMods.damage == 1.5f);
  assert(state.waveTypeMods.count("archer") == 1);
  assert(state.waveTypeMods["archer"].fireRate == 1.25f);

  RunUntilPhaseLeavesWave(state);
  assert(state.phase == Phase::WaveReward);
  assert(state.coins == killCoins + 15 + 25);
  assert(state.waveGlobalMods.damage == 1.0f);
  assert(state.waveTypeMods.empty());

  // Run 3: losing a wave fires WaveStart, does NOT fire WaveCleared, and clears wave mods.
  GameState loseState(data, data.runs[0], 42);
  for (Slot &slot : loseState.slots) {
    slot.tower.reset();
  }
  loseState.lives = 1;
  loseState.jokers.push_back(HeldJoker{"test_joker_wave_start", 0});
  loseState.jokers.push_back(HeldJoker{"test_joker_wave_cleared", 0});

  assert(PressStart(loseState));
  assert(loseState.coins == 15);
  assert(loseState.waveGlobalMods.damage == 1.5f);
  assert(!loseState.waveTypeMods.empty());

  RunUntilPhaseLeavesWave(loseState);
  assert(loseState.phase == Phase::Lost);
  assert(loseState.coins == 15);
  assert(loseState.waveGlobalMods.damage == 1.0f);
  assert(loseState.waveTypeMods.empty());
}

} // namespace

int main() {
  TestPressStartOnlyInReady();
  TestUpdateGameNoOpOutsideWave();
  TestNoTowersLosesAndClearsWaveMods();
  TestWaveClearRewardAndFinishReward();
  TestLevelEndRewardAdvanceAndWin();
  TestEmptyOfferSkipsReward();
  TestJokerWaveStartAndWaveCleared();
  std::cout << "game_loop_test passed\n";
  return 0;
}
