#include "game.hpp"

#include "tower_system.hpp" // DrawTowers
#include "wave_system.hpp"  // StartWave (for PressStart)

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
  (void)state;
  // TODO(game logic): see game.hpp (StartWave is in wave_system.hpp).
  return false;
}

void UpdateGame(GameState &state, float dt) {
  (void)state;
  (void)dt;
  // TODO(game logic): the phase machine, see game.hpp.
}

void FinishReward(GameState &state) {
  (void)state;
  // TODO(game logic): see game.hpp.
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
