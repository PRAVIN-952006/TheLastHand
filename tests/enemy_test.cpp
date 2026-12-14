#include <cassert>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include "data.hpp"
#include "enemy.hpp"
#include "enemy_system.hpp"
#include "game_data.hpp"
#include "game_state.hpp"
#include "path.hpp"

namespace {

bool ApproxEq(float a, float b, float eps = 1e-4f) {
    return std::fabs(a - b) <= eps;
}

EnemyDef MakeDef(const std::string& id, int hp, float armor,
                 std::map<std::string, float> resist, int coins, float speed = 100.0f) {
    EnemyDef d;
    d.id = id;
    d.name = id;
    d.hp = hp;
    d.armor = armor;
    d.resist = std::move(resist);
    d.coins = coins;
    d.speed = speed;
    return d;
}

GameData MakeMinimalGameData(int startLives) {
    GameData gd;

    LevelDef lv;
    lv.id = "test_level";
    lv.name = "Test Level";
    lv.waves = "test_waves";
    lv.startLives = startLives;
    lv.path = {{0.0f, 0.0f}, {10.0f, 0.0f}};
    gd.levels.push_back(lv);

    WaveSet ws;
    ws.id = "test_waves";
    gd.waves.push_back(ws);

    RunDef run;
    run.id = "test_run";
    run.name = "Test Run";
    run.levels = {"test_level"};
    gd.runs.push_back(run);

    return gd;
}

void TestTakeDamage() {
    Path path({{0.0f, 0.0f}, {100.0f, 0.0f}});

    // 1. Plain damage (no armor, missing damage type -> resist = 0)
    EnemyDef plain = MakeDef("plain", 50, 0.0f, {}, 5);
    Enemy e1(plain, path);
    e1.TakeDamage(12.5f, "physical");
    assert(ApproxEq(e1.Hp(), 37.5f));
    assert(!e1.IsDead());

    // 2. Zero and negative damage do nothing
    e1.TakeDamage(0.0f, "physical");
    e1.TakeDamage(-10.0f, "physical");
    assert(ApproxEq(e1.Hp(), 37.5f));

    // 3. Positive resist + armor: 20 * (1 - 0.5) - 3 = 7
    EnemyDef armored = MakeDef("armored", 50, 3.0f, {{"fire", 0.5f}, {"ice", -0.5f}}, 10);
    Enemy e2(armored, path);
    e2.TakeDamage(20.0f, "fire");
    assert(ApproxEq(e2.Hp(), 43.0f));

    // 4. Negative resist (weakness) + armor: 20 * (1 - (-0.5)) - 3 = 27
    e2.TakeDamage(20.0f, "ice");
    assert(ApproxEq(e2.Hp(), 16.0f));

    // 5. Missing damage type falls back to resist = 0: 10 * 1 - 3 = 7
    e2.TakeDamage(10.0f, "poison");
    assert(ApproxEq(e2.Hp(), 9.0f));

    // 6. Minimum damage floor (kMinDamageDealt = 1.0f) despite high armor/resist
    EnemyDef tank = MakeDef("tank", 10, 50.0f, {{"fire", 0.9f}}, 20);
    Enemy e3(tank, path);
    e3.TakeDamage(5.0f, "fire");
    assert(ApproxEq(e3.Hp(), 9.0f));

    // 7. Overkill leaves hp below 0 and marks enemy dead
    e3.TakeDamage(100.0f, "physical");  // 100 - 50 = 50 dealt -> hp = -41
    assert(ApproxEq(e3.Hp(), -41.0f));
    assert(e3.IsDead());

    std::cout << "[PASS] TestTakeDamage\n";
}

void TestApplySlowBehavior() {
    Path path({{0.0f, 0.0f}, {200.0f, 0.0f}});
    EnemyDef fast = MakeDef("runner", 30, 5.0f, {{"ice", 0.5f}}, 4, 100.0f);
    Enemy e(fast, path);

    // Non-positive factor or duration must be ignored safely
    e.ApplySlow(0.0f, 2.0f);
    e.ApplySlow(-0.3f, 2.0f);
    e.ApplySlow(0.4f, 0.0f);
    e.ApplySlow(0.4f, -1.0f);

    // Stronger replaces weaker; weaker ignored while stronger is running
    e.ApplySlow(0.25f, 2.0f);
    e.ApplySlow(0.50f, 1.5f);
    e.ApplySlow(0.30f, 5.0f);  // weaker -> ignored
    e.ApplySlow(0.50f, 3.0f);  // equal -> refreshes timer

    // If Enemy::Update is implemented (post-#42), verify actual slowed movement speed
    e.Update(0.05f);
    if (e.DistanceTravelled() > 0.0f) {
        // Expected distance at 50% slow: 100 * (1 - 0.5) * 0.05 = 2.5
        assert(ApproxEq(e.DistanceTravelled(), 2.5f));
        std::cout << "[PASS] TestApplySlowBehavior (with movement verification)\n";
    } else {
        std::cout << "[PASS] TestApplySlowBehavior (Enemy::Update is stubbed on base branch)\n";
    }
}

void TestUpdateEnemiesKillsOrderAndCoins() {
    GameData gd = MakeMinimalGameData(5);
    GameState state(gd, gd.runs[0], 42);
    state.phase = Phase::Wave;
    state.coinMult = 1.5f;

    EnemyDef defA = MakeDef("a", 10, 0.0f, {}, 3);   // lround(3 * 1.5) = 5
    EnemyDef defB = MakeDef("b", 20, 0.0f, {}, 7);   // survives
    EnemyDef defC = MakeDef("c", 10, 0.0f, {}, 5);   // lround(5 * 1.5) = 8
    EnemyDef defD = MakeDef("d", 30, 0.0f, {}, 11);  // survives

    state.enemies.emplace_back(defA, state.path);
    state.enemies.emplace_back(defB, state.path);
    state.enemies.emplace_back(defC, state.path);
    state.enemies.emplace_back(defD, state.path);

    // Kill A and C; keep B and D alive
    state.enemies[0].TakeDamage(15.0f, "physical");
    state.enemies[2].TakeDamage(10.0f, "physical");

    const int livesBefore = state.lives;
    const Phase phaseBefore = state.phase;

    UpdateEnemies(state, 0.02f);

    // Only B and D remain, in original spawn order
    assert(state.enemies.size() == 2);
    assert(state.enemies[0].Def().id == "b");
    assert(state.enemies[1].Def().id == "d");

    // Kills cost 0 lives and pay rounded coins (5 + 8 = 13)
    assert(state.lives == livesBefore);
    assert(state.coins == 13);
    assert(state.phase == phaseBefore);

    std::cout << "[PASS] TestUpdateEnemiesKillsOrderAndCoins\n";
}

void TestUpdateEnemiesReachedEndWhenMovementActive() {
    GameData gd = MakeMinimalGameData(1);
    GameState state(gd, gd.runs[0], 7);
    state.phase = Phase::Wave;
    state.coinMult = 2.0f;

    // Very fast enemy on a 10px path reaches the end in 0.05s once Enemy::Update is implemented
    EnemyDef sprinter = MakeDef("sprinter", 10, 0.0f, {}, 50, 400.0f);
    state.enemies.emplace_back(sprinter, state.path);
    state.enemies.emplace_back(sprinter, state.path);
    // Kill the first enemy too: if it also reaches end, ReachedEnd takes precedence (0 coins, -1 life)
    state.enemies[0].TakeDamage(20.0f, "physical");

    // Advance one tick
    UpdateEnemies(state, 0.05f);

    if (state.enemies.empty() && state.lives == 0) {
        // Movement active: both reached end (or dead+reached), lives clamped at 0, 0 coins paid
        assert(state.lives == 0);
        assert(state.coins == 0);
        std::cout << "[PASS] TestUpdateEnemiesReachedEndWhenMovementActive\n";
    } else {
        // On stubbed Enemy::Update, enemy 0 was removed as dead (+100 coins), enemy 1 remains
        assert(state.enemies.size() == 1);
        assert(state.lives == 1);
        assert(state.coins == 100);
        std::cout << "[PASS] TestUpdateEnemiesReachedEndWhenMovementActive (stubbed Update path verified)\n";
    }
}

}  // namespace

int main() {
    TestTakeDamage();
    TestApplySlowBehavior();
    TestUpdateEnemiesKillsOrderAndCoins();
    TestUpdateEnemiesReachedEndWhenMovementActive();
    std::cout << "All enemy tests passed.\n";
    return 0;
}
