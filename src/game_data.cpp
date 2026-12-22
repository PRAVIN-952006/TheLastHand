#include "game_data.hpp"

namespace {
template <class T>
const T* FindById(const std::vector<T>& items, const std::string& id) {
    for (const auto& it : items)
        if (it.id == id) return &it;
    return nullptr;
}
}  // namespace

const DamageTypeDef* GameData::FindDamageType(const std::string& id) const { return FindById(damageTypes, id); }
const RunDef* GameData::FindRun(const std::string& id) const { return FindById(runs, id); }
const EnemyDef* GameData::FindEnemy(const std::string& id) const { return FindById(enemies, id); }
const TowerDef* GameData::FindTower(const std::string& id) const { return FindById(towers, id); }
const CardDef* GameData::FindCard(const std::string& id) const { return FindById(cards, id); }
const WaveSet* GameData::FindWaveSet(const std::string& id) const { return FindById(waves, id); }
const LevelDef* GameData::FindLevel(const std::string& id) const { return FindById(levels, id); }

std::vector<const CardDef*> GameData::CardsInPool(const std::string& pool) const {
    std::vector<const CardDef*> out;
    for (const auto& c : cards)
        if (c.pool == pool) out.push_back(&c);
    return out;
}

std::string GameData::PlayableProblem() const {
    if (damageTypes.empty()) return "no valid damage type in data/damage_types";
    if (levels.empty()) return "no valid level in data/levels";
    if (enemies.empty()) return "no valid enemy in data/enemies";
    if (towers.empty()) return "no valid tower in data/towers";
    if (runs.empty()) return "no valid run in data/runs";
    if (CardsInPool(kPoolWave).empty()) return "no valid card in the \"wave\" pool (data/cards)";
    if (CardsInPool(kPoolLevelEnd).empty()) return "no valid card in the \"level_end\" pool (data/cards)";
    return "";
}

GameData LoadGameData(const std::string& dir, std::vector<std::string>& errors) {
    GameData d;
    auto add = [&](const std::vector<std::string>& more) {
        errors.insert(errors.end(), more.begin(), more.end());
    };

    // 1. each kind on its own: load, then validate the files one by one
    add(ValidateDamageTypes(LoadAllDamageTypes(dir + "/damage_types", errors), &d.damageTypes));

    std::vector<EnemyDef> enemies;
    add(ValidateEnemies(LoadAllEnemies(dir + "/enemies", errors), &enemies));
    std::vector<TowerDef> towers;
    add(ValidateTowers(LoadAllTowers(dir + "/towers", errors), &towers));
    std::vector<CardDef> cards;
    add(ValidateCards(LoadAllCards(dir + "/cards", errors), &cards));
    std::vector<WaveSet> waves;
    add(ValidateWaveSets(LoadAllWaveSets(dir + "/waves", errors), &waves));
    std::vector<LevelDef> levels;
    add(ValidateLevels(LoadAllLevels(dir + "/levels", errors), &levels));
    std::vector<RunDef> runs;
    add(ValidateRuns(LoadAllRuns(dir + "/runs", errors), &runs));

    // 2. references between kinds (each item that points at something missing is left out)
    for (const auto& t : towers) {
        if (!d.FindDamageType(t.damageType)) {
            errors.push_back(t.file + ": unknown damage_type '" + t.damageType +
                             "' (add data/damage_types/" + t.damageType + ".json)");
            continue;
        }
        d.towers.push_back(t);
    }

    for (const auto& e : enemies) {
        bool ok = true;
        for (const auto& kv : e.resist)
            if (!d.FindDamageType(kv.first)) {
                errors.push_back(e.file + ": resist uses unknown damage type '" + kv.first + "'");
                ok = false;
            }
        if (ok) d.enemies.push_back(e);
    }

    for (const auto& c : cards) {
        bool ok = true;
        for (size_t i = 0; i < c.effects.size(); ++i) {
            const Effect& e = c.effects[i];
            std::string where = c.file + ": effect " + std::to_string(i + 1);
            bool needsTarget = (e.type != EffectType::CoinMult && e.type != EffectType::Coins);
            bool wildcard = (e.target == "all" || e.target == "any");
            if (needsTarget && !wildcard && !d.FindTower(e.target)) {
                errors.push_back(where + " targets unknown tower '" + e.target + "'");
                ok = false;
            }
            if (e.type == EffectType::ChangeTower && !d.FindTower(e.to)) {
                errors.push_back(where + " changes to unknown tower '" + e.to + "'");
                ok = false;
            }
        }
        if (!c.trigger.tower.empty() && !d.FindTower(c.trigger.tower)) {
            errors.push_back(c.file + ": trigger.tower references unknown tower '" + c.trigger.tower + "'");
            ok = false;
        }
        if (ok) d.cards.push_back(c);
    }

    for (const auto& s : waves) {
        bool ok = true;
        for (size_t w = 0; w < s.waves.size(); ++w)
            for (size_t g = 0; g < s.waves[w].groups.size(); ++g) {
                const std::string& id = s.waves[w].groups[g].enemy;
                if (!d.FindEnemy(id)) {
                    errors.push_back(s.file + ": wave " + std::to_string(w + 1) + ", group " +
                                     std::to_string(g + 1) + " uses unknown enemy '" + id + "'");
                    ok = false;
                }
            }
        if (ok) d.waves.push_back(s);
    }

    for (const auto& lv : levels) {
        bool ok = true;
        if (!d.FindWaveSet(lv.waves)) {
            errors.push_back(lv.file + ": unknown wave set '" + lv.waves +
                             "' (add data/waves/" + lv.waves + ".json or fix the name)");
            ok = false;
        }
        for (size_t i = 0; i < lv.slots.size(); ++i)
            if (!d.FindTower(lv.slots[i].tower)) {
                errors.push_back(lv.file + ": slot " + std::to_string(i + 1) +
                                 " starts with unknown tower '" + lv.slots[i].tower + "'");
                ok = false;
            }
        if (ok) d.levels.push_back(lv);
    }

    for (const auto& r : runs) {
        bool ok = true;
        for (const auto& id : r.levels)
            if (!d.FindLevel(id)) {
                errors.push_back(r.file + ": unknown level '" + id + "'");
                ok = false;
            }
        if (ok) d.runs.push_back(r);
    }
    return d;
}
