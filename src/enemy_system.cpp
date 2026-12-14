#include "enemy_system.hpp"

#include <algorithm>
#include <cmath>

void UpdateEnemies(GameState& state, float dt) {
    for (auto& enemy : state.enemies) {
        enemy.Update(dt);
    }

    auto it = std::remove_if(state.enemies.begin(), state.enemies.end(), [&](const Enemy& enemy) {
        if (enemy.ReachedEnd()) {
            state.lives = std::max(0, state.lives - 1);
            return true;
        }
        if (enemy.IsDead()) {
            state.coins += static_cast<int>(std::lround(enemy.Def().coins * state.coinMult));
            return true;
        }
        return false;
    });
    state.enemies.erase(it, state.enemies.end());
}
