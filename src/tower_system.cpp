#include "tower_system.hpp"

#include <algorithm>
#include <random>

namespace {
const Tower *TowerAt(const GameState &state, int slot) {
  if (slot < 0 || slot >= static_cast<int>(state.slots.size()))
    return nullptr;
  const auto &tower = state.slots[slot].tower;
  return tower && tower->def ? &*tower : nullptr;
}

// Both the selection check and the merge must agree on the resulting tower.
const TowerDef *MergeResult(const GameState &state, int slotA, int slotB) {
  if (slotA == slotB)
    return nullptr;
  const Tower *a = TowerAt(state, slotA);
  const Tower *b = TowerAt(state, slotB);
  if (!a || !b || a->level != b->level || a->level >= kTowerLevels)
    return nullptr;

  const auto &first = a->def->id;
  const auto &second = b->def->id;
  if (first == second)
    return a->def;

  // A hybrid is registered as <type>_<type> in either order. If both
  // names exist, selecting a different slot first must not decide the result.
  const auto *forward = state.data.FindTower(first + "_" + second);
  const auto *reverse = state.data.FindTower(second + "_" + first);
  if (forward && reverse)
    return nullptr;
  return forward ? forward : reverse;
}
} // namespace

TowerStats EffectiveStats(const GameState &state, const Tower &tower) {
  const TowerLevelStats &base = tower.def->levels[tower.level - 1];
  StatMods m = state.globalMods;
  auto it = state.typeMods.find(tower.def->id);
  if (it != state.typeMods.end()) {
    m.damage *= it->second.damage;
    m.range *= it->second.range;
    m.fireRate *= it->second.fireRate;
  }
  // Wave-only buffs from wave_start jokers.
  m.damage *= state.waveGlobalMods.damage;
  m.range *= state.waveGlobalMods.range;
  m.fireRate *= state.waveGlobalMods.fireRate;
  auto waveIt = state.waveTypeMods.find(tower.def->id);
  if (waveIt != state.waveTypeMods.end()) {
    m.damage *= waveIt->second.damage;
    m.range *= waveIt->second.range;
    m.fireRate *= waveIt->second.fireRate;
  }
  m.damage *= tower.bonus.damage;
  m.range *= tower.bonus.range;
  m.fireRate *= tower.bonus.fireRate;
  return TowerStats{base.damage * m.damage,
                    base.range * m.range,
                    base.fireRate * m.fireRate,
                    base.splashRadius,
                    base.slowFactor,
                    base.slowDuration,
                    tower.def->projectileSpeed};
}

bool LevelUpTower(GameState &state, int slot) {
  const Tower *tower = TowerAt(state, slot);
  if (!tower || tower->level >= kTowerLevels)
    return false;
  ++state.slots[slot].tower->level;
  return true;
}

bool CanMerge(const GameState &state, int slotA, int slotB) {
  return MergeResult(state, slotA, slotB) != nullptr;
}

bool MergeTowers(GameState &state, int slotA, int slotB, const Effect &merge) {
  const TowerDef *result = MergeResult(state, slotA, slotB);
  if (!result)
    return false;

  Tower &a = *state.slots[slotA].tower;
  if (a.def != result && !ChangeTowerType(state, slotA, result->id))
    return false;
  if (!LevelUpTower(state, slotA))
    return false;
  state.slots[slotB].tower.reset();

  if (std::bernoulli_distribution(merge.bonusChance)(state.rng)) {
    auto boost = [&](float &stat) {
      stat = std::min(stat * merge.bonusValue, kMaxMergeBonus);
    };
    switch (merge.bonusStat) {
    case BuffStat::Damage:
      boost(a.bonus.damage);
      break;
    case BuffStat::Range:
      boost(a.bonus.range);
      break;
    case BuffStat::FireRate:
      boost(a.bonus.fireRate);
      break;
    }
  }
  return true;
}

bool ChangeTowerType(GameState &state, int slot, const std::string &towerId) {
  const Tower *current = TowerAt(state, slot);
  if (!current || current->def->id == towerId)
    return false;
  const TowerDef *next = state.data.FindTower(towerId);
  if (!next)
    return false;

  Tower &tower = *state.slots[slot].tower;
  tower.def = next;
  tower.cooldown = 0.0f;
  return true;
}

void UpdateTowers(GameState &state, float dt) {
  if (state.phase != Phase::Wave)
    return;

  for (Slot &slot : state.slots) {
    if (!slot.tower || !slot.tower->def)
      continue;

    Tower &tower = *slot.tower;
    const TowerStats stats = EffectiveStats(state, tower);

    tower.shotFlash = std::max(0.0f, tower.shotFlash - dt);
    tower.cooldown = std::max(0.0f, tower.cooldown - dt);

    if (tower.cooldown > 0.0f)
      continue;

    const float rangeSq = stats.range * stats.range;
    Enemy *target = nullptr;
    float bestTravelled = -1.0f;

    for (Enemy &enemy : state.enemies) {
      if (enemy.IsDead())
        continue;
      const Vector2 pos = enemy.Position();
      const float dx = pos.x - slot.pos.x;
      const float dy = pos.y - slot.pos.y;
      if (dx * dx + dy * dy > rangeSq)
        continue;

      const float travelled = enemy.DistanceTravelled();
      if (!target || travelled > bestTravelled) {
        target = &enemy;
        bestTravelled = travelled;
      }
    }

    if (!target)
      continue;

    target->TakeDamage(stats.damage, tower.def->damageType);
    if (stats.fireRate > 0.0f)
      tower.cooldown = 1.0f / stats.fireRate;
    const Vector2 hitPos = target->Position();
    tower.shotX = hitPos.x;
    tower.shotY = hitPos.y;
    tower.shotFlash = 0.1f;
  }
}

void DrawTowers(const GameState &state, const Assets &assets) {
  (void)state;
  (void)assets;
  // TODO(tower): draw sprite "tower_<id>" with assets.DrawSprite, else a
  // coloured shape.
}
