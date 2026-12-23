#include "tower_system.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr float kEps = 1e-4f;

bool Near(float a, float b, float eps = kEps) {
  return std::fabs(a - b) <= eps;
}

void Check(bool passed, const char *name) {
  if (!passed)
    throw std::runtime_error(name);
  std::cout << "[PASS] " << name << '\n';
}

Slot MakeSlot(float x, float y, const TowerDef *def = nullptr, int level = 1) {
  Slot s;
  s.pos = {x, y};
  if (def) {
    Tower t;
    t.def = def;
    t.level = level;
    s.tower = t;
  }
  return s;
}

void AdvanceEnemy(Enemy &enemy, float totalSeconds) {
  // Enemy::Update clamps/expects small steps (<= 0.05s).
  float remaining = totalSeconds;
  while (remaining > 0.0f) {
    const float step = remaining > 0.05f ? 0.05f : remaining;
    enemy.Update(step);
    remaining -= step;
  }
}

void TestNoActionConditions(const GameData &data) {
  const TowerDef *archer = data.FindTower("archer");
  const EnemyDef *grunt = data.FindEnemy("grunt");
  Check(archer != nullptr && grunt != nullptr,
        "Data contains archer tower and grunt enemy");

  // 1. Non-Wave phases do nothing (neither shoot nor tick timers).
  for (Phase p : {Phase::Ready, Phase::WaveReward, Phase::LevelReward,
                  Phase::Won, Phase::Lost}) {
    GameState state(data, data.runs[0], 1);
    state.path = Path({{0.0f, 0.0f}, {400.0f, 0.0f}});
    state.slots = {MakeSlot(0.0f, 0.0f, archer)};
    state.slots[0].tower->cooldown = 0.3f;
    state.slots[0].tower->shotFlash = 0.08f;
    state.enemies.emplace_back(*grunt, state.path);
    state.phase = p;

    const float hpBefore = state.enemies[0].Hp();
    UpdateTowers(state, 0.5f);
    Check(Near(state.enemies[0].Hp(), hpBefore) &&
              Near(state.slots[0].tower->cooldown, 0.3f) &&
              Near(state.slots[0].tower->shotFlash, 0.08f),
          "UpdateTowers does nothing outside Phase::Wave");
  }

  // 2. Empty slot is skipped safely and no enemy in range means no shot.
  {
    GameState state(data, data.runs[0], 2);
    state.phase = Phase::Wave;
    state.path = Path({{0.0f, 0.0f}, {400.0f, 0.0f}});
    // Archer L1 range is 120; place tower at y = 200 so enemy at (0, 0) is out
    // of range.
    state.slots = {MakeSlot(0.0f, 0.0f, nullptr), MakeSlot(0.0f, 200.0f, archer)};
    state.enemies.emplace_back(*grunt, state.path);

    const float hpBefore = state.enemies[0].Hp();
    UpdateTowers(state, 0.05f);
    Check(Near(state.enemies[0].Hp(), hpBefore) &&
              Near(state.slots[1].tower->cooldown, 0.0f) &&
              Near(state.slots[1].tower->shotFlash, 0.0f),
          "Empty slot is skipped and out-of-range enemy is not shot");
  }
}

void TestRangeBoundary(const GameData &data) {
  const TowerDef *archer = data.FindTower("archer");
  const EnemyDef *grunt = data.FindEnemy("grunt");
  const float range = archer->levels[0].range;

  // Just inside range -> shot.
  {
    GameState state(data, data.runs[0], 3);
    state.phase = Phase::Wave;
    state.path = Path({{0.0f, 0.0f}, {400.0f, 0.0f}});
    state.slots = {MakeSlot(0.0f, range - 0.5f, archer)};
    state.enemies.emplace_back(*grunt, state.path);

    const float hpBefore = state.enemies[0].Hp();
    UpdateTowers(state, 0.05f);
    Check(state.enemies[0].Hp() < hpBefore,
          "Enemy just inside range is shot");
  }

  // Just outside range -> not shot.
  {
    GameState state(data, data.runs[0], 4);
    state.phase = Phase::Wave;
    state.path = Path({{0.0f, 0.0f}, {400.0f, 0.0f}});
    state.slots = {MakeSlot(0.0f, range + 0.5f, archer)};
    state.enemies.emplace_back(*grunt, state.path);

    const float hpBefore = state.enemies[0].Hp();
    UpdateTowers(state, 0.05f);
    Check(Near(state.enemies[0].Hp(), hpBefore),
          "Enemy just outside range is not shot");
  }
}

void TestTargetPriorityAndTieBreak(const GameData &data) {
  const TowerDef *archer = data.FindTower("archer");
  const EnemyDef *grunt = data.FindEnemy("grunt");

  // Two enemies in range: the one further along the path is shot even when
  // the other enemy is much closer to the tower.
  {
    GameState state(data, data.runs[0], 5);
    state.phase = Phase::Wave;
    state.path = Path({{0.0f, 0.0f}, {400.0f, 0.0f}});
    state.slots = {MakeSlot(10.0f, 0.0f, archer)};
    state.enemies.emplace_back(*grunt, state.path);
    state.enemies.emplace_back(*grunt, state.path);
    // Grunt moves at 60 px/s:
    // enemy[0] -> x = 12 (2 px from tower, smaller DistanceTravelled)
    // enemy[1] -> x = 90 (80 px from tower, inside 120 px range, larger DistanceTravelled)
    AdvanceEnemy(state.enemies[0], 0.2f);
    AdvanceEnemy(state.enemies[1], 1.5f);

    const float dist0 = std::fabs(state.enemies[0].Position().x - 10.0f);
    const float dist1 = std::fabs(state.enemies[1].Position().x - 10.0f);
    Check(dist0 < dist1 &&
              state.enemies[1].DistanceTravelled() >
                  state.enemies[0].DistanceTravelled(),
          "Setup: further-along enemy is farther from the tower than the earlier enemy");

    const float hp0 = state.enemies[0].Hp();
    const float hp1 = state.enemies[1].Hp();
    UpdateTowers(state, 0.05f);
    Check(Near(state.enemies[0].Hp(), hp0) && state.enemies[1].Hp() < hp1,
          "Further-along enemy in range is targeted over closer enemy");
  }

  // Tie in DistanceTravelled(): earlier enemy in state.enemies is shot.
  {
    GameState state(data, data.runs[0], 6);
    state.phase = Phase::Wave;
    state.path = Path({{0.0f, 0.0f}, {400.0f, 0.0f}});
    state.slots = {MakeSlot(30.0f, 0.0f, archer)};
    state.enemies.emplace_back(*grunt, state.path);
    state.enemies.emplace_back(*grunt, state.path);
    AdvanceEnemy(state.enemies[0], 0.5f);
    AdvanceEnemy(state.enemies[1], 0.5f);

    const float hp0 = state.enemies[0].Hp();
    const float hp1 = state.enemies[1].Hp();
    UpdateTowers(state, 0.05f);
    Check(state.enemies[0].Hp() < hp0 && Near(state.enemies[1].Hp(), hp1),
          "Tie in DistanceTravelled goes to earlier enemy in state.enemies");
  }
}

void TestDeadEnemyNotTargetedAndNotRemoved(const GameData &data) {
  const TowerDef *archer = data.FindTower("archer");
  const EnemyDef *grunt = data.FindEnemy("grunt");

  GameState state(data, data.runs[0], 7);
  state.phase = Phase::Wave;
  state.path = Path({{0.0f, 0.0f}, {400.0f, 0.0f}});
  state.slots = {MakeSlot(30.0f, 0.0f, archer)};
  state.enemies.emplace_back(*grunt, state.path);
  state.enemies.emplace_back(*grunt, state.path);

  // Enemy 0 is further along, but already dead.
  AdvanceEnemy(state.enemies[0], 1.0f);
  state.enemies[0].TakeDamage(1000.0f, "physical");
  Check(state.enemies[0].IsDead(), "Setup: first enemy is dead");

  const float deadHpBefore = state.enemies[0].Hp();
  const float aliveHpBefore = state.enemies[1].Hp();
  UpdateTowers(state, 0.05f);

  Check(state.enemies.size() == 2 &&
            Near(state.enemies[0].Hp(), deadHpBefore) &&
            state.enemies[1].Hp() < aliveHpBefore,
        "Dead enemy is skipped, not removed, and living enemy is targeted");
}

void TestCooldownAndSingleShotPerCall(const GameData &data) {
  const TowerDef *frost = data.FindTower("frost"); // L1 fire_rate = 1.0
  const EnemyDef *knight = data.FindEnemy("knight");
  Check(frost != nullptr && knight != nullptr,
        "Data contains frost tower and knight enemy");

  GameState state(data, data.runs[0], 8);
  state.phase = Phase::Wave;
  state.path = Path({{0.0f, 0.0f}, {400.0f, 0.0f}});
  state.slots = {MakeSlot(0.0f, 0.0f, frost)};
  // Make effective fire rate exactly 2.0 (1.0 * 2.0) -> 0.5 s per shot.
  state.globalMods.fireRate = 2.0f;
  state.globalMods.damage = 5.0f; // 1.0 * 5.0 = 5.0 damage -> 3.0 after knight armor 2
  state.enemies.emplace_back(*knight, state.path);

  const float hp0 = state.enemies[0].Hp();
  // Shot 1 immediately at cooldown 0.
  UpdateTowers(state, 0.05f);
  const float hp1 = state.enemies[0].Hp();
  const float dmgPerShot = hp0 - hp1;
  Check(dmgPerShot > 0.0f && Near(state.slots[0].tower->cooldown, 0.5f),
        "First shot deals damage and sets cooldown to 1 / fireRate (0.5s)");

  // After 0.4s, still on cooldown (0.1s left) -> no shot.
  UpdateTowers(state, 0.4f);
  Check(Near(state.enemies[0].Hp(), hp1) &&
            Near(state.slots[0].tower->cooldown, 0.1f),
        "Tower does not shoot while cooldown > 0");

  // After another 0.1s, cooldown reaches 0 -> second shot fires.
  UpdateTowers(state, 0.1f);
  const float hp2 = state.enemies[0].Hp();
  Check(Near(hp1 - hp2, dmgPerShot) &&
            Near(state.slots[0].tower->cooldown, 0.5f),
        "Tower shoots again after 0.5s total elapsed");

  // Even a very long dt (3.0s) fires at most once in a single call.
  UpdateTowers(state, 3.0f);
  const float hp3 = state.enemies[0].Hp();
  Check(Near(hp2 - hp3, dmgPerShot) &&
            Near(state.slots[0].tower->cooldown, 0.5f),
        "Long dt produces at most one shot per UpdateTowers call");
}

void TestDamageTypeArmorAndResist(const GameData &data) {
  const TowerDef *cannon = data.FindTower("cannon"); // fire, L1 damage 6
  const EnemyDef *grunt = data.FindEnemy("grunt");   // no armor/resist
  const EnemyDef *knight = data.FindEnemy("knight"); // armor 2
  const EnemyDef *frostling =
      data.FindEnemy("frostling"); // resist ice 0.7, fire -0.3
  Check(cannon != nullptr && grunt != nullptr && knight != nullptr &&
            frostling != nullptr,
        "Data contains cannon, grunt, knight, and frostling");

  auto shotDamage = [&](const EnemyDef *enemyDef) {
    GameState state(data, data.runs[0], 9);
    state.phase = Phase::Wave;
    state.path = Path({{0.0f, 0.0f}, {400.0f, 0.0f}});
    state.slots = {MakeSlot(0.0f, 0.0f, cannon)};
    state.enemies.emplace_back(*enemyDef, state.path);
    const float before = state.enemies[0].Hp();
    UpdateTowers(state, 0.05f);
    return before - state.enemies[0].Hp();
  };

  const float dmgGrunt = shotDamage(grunt);         // 6.0
  const float dmgKnight = shotDamage(knight);       // 6.0 - 2.0 = 4.0
  const float dmgFrostling = shotDamage(frostling); // 6.0 * (1 - (-0.3)) = 7.8

  Check(Near(dmgGrunt, 6.0f) && Near(dmgKnight, 4.0f) &&
            Near(dmgFrostling, 7.8f),
        "Damage uses tower damageType against enemy armor and resist");
}

void TestGlobalBuffAndTowerLevel(const GameData &data) {
  const TowerDef *archer = data.FindTower("archer"); // L1 dmg 3, L3 dmg 8
  const EnemyDef *grunt = data.FindEnemy("grunt");

  auto oneShotDamage = [&](int level, float globalDmgMod) {
    GameState state(data, data.runs[0], 10);
    state.phase = Phase::Wave;
    state.path = Path({{0.0f, 0.0f}, {400.0f, 0.0f}});
    state.slots = {MakeSlot(0.0f, 0.0f, archer, level)};
    state.globalMods.damage = globalDmgMod;
    state.enemies.emplace_back(*grunt, state.path);
    const float before = state.enemies[0].Hp();
    UpdateTowers(state, 0.05f);
    return before - state.enemies[0].Hp();
  };

  const float baseL1 = oneShotDamage(1, 1.0f);
  const float buffedL1 = oneShotDamage(1, 1.5f);
  const float baseL3 = oneShotDamage(3, 1.0f);

  Check(Near(baseL1, 3.0f) && Near(buffedL1, 4.5f) && Near(baseL3, 8.0f),
        "globalMods buff raises damage and higher tower level uses higher stats");
}

void TestShotTracerAndFlashCountdown(const GameData &data) {
  const TowerDef *archer = data.FindTower("archer");
  const EnemyDef *grunt = data.FindEnemy("grunt");

  GameState state(data, data.runs[0], 11);
  state.phase = Phase::Wave;
  state.path = Path({{0.0f, 0.0f}, {400.0f, 0.0f}});
  state.slots = {MakeSlot(50.0f, 0.0f, archer)};
  state.enemies.emplace_back(*grunt, state.path);
  AdvanceEnemy(state.enemies[0], 0.5f); // moves 30 px along +x -> (30, 0)
  const Vector2 expectedPos = state.enemies[0].Position();

  UpdateTowers(state, 0.05f);
  const Tower &t = *state.slots[0].tower;
  Check(Near(t.shotX, expectedPos.x) && Near(t.shotY, expectedPos.y) &&
            Near(t.shotFlash, 0.1f),
        "Shot records target position in shotX/shotY and sets shotFlash = 0.1");

  // Count down partially (tower still on cooldown).
  UpdateTowers(state, 0.04f);
  Check(Near(t.shotFlash, 0.06f), "shotFlash counts down by dt");

  // Count down past 0 -> clamped at 0.
  UpdateTowers(state, 0.1f);
  Check(Near(t.shotFlash, 0.0f), "shotFlash clamps at 0");
}

} // namespace

int main() {
  std::vector<std::string> errors;
  GameData data = LoadGameData("data", errors);
  try {
    Check(errors.empty(), "LoadGameData(\"data\", errors) succeeds");
    Check(!data.runs.empty(), "GameData has at least one run");
    TestNoActionConditions(data);
    TestRangeBoundary(data);
    TestTargetPriorityAndTieBreak(data);
    TestDeadEnemyNotTargetedAndNotRemoved(data);
    TestCooldownAndSingleShotPerCall(data);
    TestDamageTypeArmorAndResist(data);
    TestGlobalBuffAndTowerLevel(data);
    TestShotTracerAndFlashCountdown(data);
  } catch (const std::exception &err) {
    std::cerr << "[FAIL] " << err.what() << '\n';
    return 1;
  }
  std::cout << "All tower combat checks passed.\n";
  return 0;
}
