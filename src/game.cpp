#include "game.hpp"

#include "card_system.hpp"  // OfferCards
#include "enemy_system.hpp" // UpdateEnemies
#include "joker_system.hpp" // FireJokers, ClearWaveMods
#include "tower_system.hpp" // DrawTowers, UpdateTowers
#include "wave_system.hpp"  // StartWave, UpdateSpawner, WaveFinished

GameState::GameState(const GameData &d, const RunDef &r, unsigned seed)
    : data(d), run(r), path(std::vector<Vector2>{}), rng(seed) {
  StartLevel(*this, 0);
}

void StartLevel(GameState &state, int levelIndex) {
  state.levelIndex = levelIndex;
  state.level = state.data.FindLevel(state.run.levels[levelIndex]);
  state.waves = state.data.FindWaveSet(state.level->waves);
  state.path = Path::FromLevel(*state.level);
  state.lives = state.level->startLives;
  state.wave = 0;
  state.enemies.clear();
  state.offered.clear();
  state.pending = PendingPick{};
  state.pendingJoker.clear();
  state.waveGlobalMods = StatMods{};
  state.waveTypeMods.clear();
  // Every tower point starts with the tower the level file names (validated at
  // load time).
  state.slots.clear();
  for (const auto &s : state.level->slots) {
    const TowerDef *def = state.data.FindTower(s.tower);
    state.slots.push_back(
        Slot{s.pos, def ? std::optional<Tower>(Tower{def, 1}) : std::nullopt});
  }
  state.phase = Phase::Ready;
}

bool PressStart(GameState &state) {
  if (state.phase != Phase::Ready) {
    return false;
  }
  StartWave(state);
  FireJokers(state, {JokerEvent::WaveStart, nullptr});
  return true;
}

void UpdateGame(GameState &state, float dt) {
  if (state.phase != Phase::Wave) {
    return;
  }

  UpdateSpawner(state, dt);
  UpdateEnemies(state, dt);
  UpdateTowers(state, dt);

  if (state.lives <= 0) {
    ClearWaveMods(state);
    state.phase = Phase::Lost;
    return;
  }

  if (WaveFinished(state)) {
    FireJokers(state, {JokerEvent::WaveCleared, nullptr});
    ClearWaveMods(state);
    ++state.wave;

    if (state.wave < state.TotalWaves()) {
      OfferCards(state, kPoolWave, state.run.offerCount);
      state.phase = Phase::WaveReward;
    } else {
      OfferCards(state, kPoolLevelEnd, state.run.offerCount);
      state.phase = Phase::LevelReward;
    }

    if (state.offered.empty()) {
      FinishReward(state);
    }
  }
}

void FinishReward(GameState &state) {
  const Phase previousPhase = state.phase;
  state.offered.clear();
  state.pending = PendingPick{};
  state.pendingJoker.clear();

  if (previousPhase == Phase::WaveReward) {
    state.phase = Phase::Ready;
  } else if (previousPhase == Phase::LevelReward) {
    if (state.levelIndex + 1 < static_cast<int>(state.run.levels.size())) {
      StartLevel(state, state.levelIndex + 1);
    } else {
      state.phase = Phase::Won;
    }
  }
}

void DrawGame(const GameState &state, const Assets &assets) {
  const LevelDef &lv = *state.level;
  ClearBackground(Color{(unsigned char)lv.bg[0], (unsigned char)lv.bg[1],
                        (unsigned char)lv.bg[2], 255});
  state.path.Draw();
  for (const auto &s : state.slots) {
    DrawCircleV(Vector2{s.pos.x, s.pos.y}, 18.0f, Fade(WHITE, 0.25f));
    DrawCircleLines((int)s.pos.x, (int)s.pos.y, 18.0f, RAYWHITE);
  }
  DrawTowers(state, assets);
  for (const auto &e : state.enemies)
    e.Draw(assets);
}
