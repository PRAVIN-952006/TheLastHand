#include "card.hpp"
#include "game_data.hpp"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace fs = std::filesystem;

namespace {

struct TempDir {
  fs::path path;
  explicit TempDir(const std::string &name) {
    path = fs::temp_directory_path() / name;
    std::error_code ec;
    fs::remove_all(path, ec);
    fs::create_directories(path);
  }
  ~TempDir() {
    std::error_code ec;
    fs::remove_all(path, ec);
  }
  std::string WriteFile(const std::string &relPath,
                        const std::string &content) const {
    fs::path full = path / relPath;
    fs::create_directories(full.parent_path());
    std::ofstream out(full);
    assert(out.good());
    out << content;
    out.close();
    return full.string();
  }
};

std::vector<std::string> LoadAndValidate(const TempDir &dir,
                                         const std::string &filename,
                                         const std::string &jsonText,
                                         CardDef *loadedOut = nullptr) {
  std::string file = dir.WriteFile(filename, jsonText);
  CardDef def = LoadCardFile(file);
  if (loadedOut)
    *loadedOut = def;
  return ValidateCards({def});
}

void ExpectLoadThrows(const TempDir &dir, const std::string &filename,
                      const std::string &jsonText,
                      const std::vector<std::string> &expectedSubstrings) {
  std::string file = dir.WriteFile(filename, jsonText);
  bool threw = false;
  std::string message;
  try {
    (void)LoadCardFile(file);
  } catch (const std::runtime_error &e) {
    threw = true;
    message = e.what();
  }
  assert(threw && "Expected LoadCardFile to throw");
  for (const std::string &sub : expectedSubstrings) {
    assert(message.find(sub) != std::string::npos);
  }
}

void ExpectValidationError(const TempDir &dir, const std::string &filename,
                           const std::string &jsonText,
                           const std::string &expectedSubstring = "") {
  std::vector<std::string> errs = LoadAndValidate(dir, filename, jsonText);
  assert(!errs.empty());
  if (!expectedSubstring.empty()) {
    bool found = false;
    for (const std::string &e : errs) {
      if (e.find(expectedSubstring) != std::string::npos) {
        found = true;
        break;
      }
    }
    assert(found);
  }
}

void TestValidJokers(const TempDir &dir) {
  // 1. Passive joker (buff + coin_mult)
  {
    CardDef d;
    auto errs = LoadAndValidate(
        dir, "valid_passive.json",
        R"({
          "id": "joker_passive_test",
          "name": "Passive Test",
          "author": "tester",
          "pool": "level_end",
          "weight": 2,
          "description": "All towers +25% damage and +20% coins per kill.",
          "effects": [
            { "type": "buff", "target": "all", "stat": "damage", "value": 1.25 },
            { "type": "coin_mult", "value": 1.2 }
          ]
        })",
        &d);
    assert(errs.empty());
    assert(d.id == "joker_passive_test");
    assert(d.pool == kPoolLevelEnd);
    assert(d.trigger.on == JokerEvent::None);
    assert(d.trigger.effect.empty());
    assert(d.trigger.tower.empty());
    assert(d.retrigger == 0);
    assert(d.effects.size() == 2);
    assert(d.effects[0].type == EffectType::Buff);
    assert(d.effects[0].target == "all");
    assert(d.effects[0].stat == BuffStat::Damage);
    assert(std::fabs(d.effects[0].value - 1.25f) < 1e-5f);
    assert(d.effects[1].type == EffectType::CoinMult);
    assert(std::fabs(d.effects[1].value - 1.2f) < 1e-5f);
  }

  // 2. wave_start joker (buff + coins)
  {
    CardDef d;
    auto errs = LoadAndValidate(
        dir, "valid_wave_start.json",
        R"({
          "id": "joker_wave_start_test",
          "name": "Archer Frenzy",
          "author": "tester",
          "pool": "level_end",
          "weight": 2,
          "description": "At wave start, archers shoot faster and gain 15 coins.",
          "trigger": { "on": "wave_start" },
          "effects": [
            { "type": "buff", "target": "archer", "stat": "fire_rate", "value": 2.0 },
            { "type": "coins", "value": 15 }
          ]
        })",
        &d);
    assert(errs.empty());
    assert(d.trigger.on == JokerEvent::WaveStart);
    assert(d.trigger.effect.empty());
    assert(d.trigger.tower.empty());
    assert(d.retrigger == 0);
    assert(d.effects.size() == 2);
    assert(d.effects[0].type == EffectType::Buff);
    assert(d.effects[0].target == "archer");
    assert(d.effects[0].stat == BuffStat::FireRate);
    assert(std::fabs(d.effects[0].value - 2.0f) < 1e-5f);
    assert(d.effects[1].type == EffectType::Coins);
    assert(std::fabs(d.effects[1].value - 15.0f) < 1e-5f);
  }

  // 3. wave_cleared joker (coins only)
  {
    CardDef d;
    auto errs = LoadAndValidate(
        dir, "valid_wave_cleared.json",
        R"({
          "id": "joker_wave_cleared_test",
          "name": "Wave Bounty",
          "author": "tester",
          "pool": "level_end",
          "weight": 3,
          "description": "Gain 10 coins when a wave is cleared.",
          "trigger": { "on": "wave_cleared" },
          "effects": [
            { "type": "coins", "value": 10 }
          ]
        })",
        &d);
    assert(errs.empty());
    assert(d.trigger.on == JokerEvent::WaveCleared);
    assert(d.trigger.effect.empty());
    assert(d.trigger.tower.empty());
    assert(d.retrigger == 0);
    assert(d.effects.size() == 1);
    assert(d.effects[0].type == EffectType::Coins);
    assert(std::fabs(d.effects[0].value - 10.0f) < 1e-5f);
  }

  // 4. card_played joker (with effect filter, tower filter, retrigger, and coins)
  {
    CardDef d;
    auto errs = LoadAndValidate(
        dir, "valid_card_played.json",
        R"({
          "id": "joker_card_played_test",
          "name": "Echo Quiver",
          "author": "tester",
          "pool": "level_end",
          "weight": 1,
          "description": "Whenever you play an archer buff card, retrigger it twice and gain 5 coins.",
          "trigger": { "on": "card_played", "effect": "buff", "tower": "archer" },
          "retrigger": 2,
          "effects": [
            { "type": "coins", "value": 5 }
          ]
        })",
        &d);
    assert(errs.empty());
    assert(d.trigger.on == JokerEvent::CardPlayed);
    assert(d.trigger.effect == "buff");
    assert(d.trigger.tower == "archer");
    assert(d.retrigger == 2);
    assert(d.effects.size() == 1);
    assert(d.effects[0].type == EffectType::Coins);
    assert(std::fabs(d.effects[0].value - 5.0f) < 1e-5f);
  }

  // 5. card_played joker with retrigger only (no effects array)
  {
    CardDef d;
    auto errs = LoadAndValidate(
        dir, "valid_card_played_retrigger_only.json",
        R"({
          "id": "joker_retrigger_only",
          "name": "Double Tap",
          "pool": "level_end",
          "trigger": { "on": "card_played", "tower": "cannon" },
          "retrigger": 1
        })",
        &d);
    assert(errs.empty());
    assert(d.trigger.on == JokerEvent::CardPlayed);
    assert(d.trigger.tower == "cannon");
    assert(d.retrigger == 1);
    assert(d.effects.empty());
  }

  // 6. card_played joker with coins only (no retrigger)
  {
    CardDef d;
    auto errs = LoadAndValidate(
        dir, "valid_card_played_coins_only.json",
        R"({
          "id": "joker_coins_only",
          "name": "Card Tax",
          "pool": "level_end",
          "trigger": { "on": "card_played", "effect": "merge" },
          "effects": [
            { "type": "coins", "value": 100 }
          ]
        })",
        &d);
    assert(errs.empty());
    assert(d.trigger.on == JokerEvent::CardPlayed);
    assert(d.trigger.effect == "merge");
    assert(d.retrigger == 0);
    assert(d.effects.size() == 1);
    assert(std::fabs(d.effects[0].value - 100.0f) < 1e-5f);
  }
}

void TestInvalidRules(const TempDir &dir) {
  // Rule: coins effect is only allowed on level_end cards
  ExpectValidationError(
      dir, "invalid_wave_coins.json",
      R"({
        "id": "wave_coins",
        "pool": "wave",
        "effects": [ { "type": "coins", "value": 5 } ]
      })",
      "level_end");

  // Rule: trigger is only allowed on level_end cards
  ExpectValidationError(
      dir, "invalid_wave_trigger.json",
      R"({
        "id": "wave_trigger",
        "pool": "wave",
        "trigger": { "on": "wave_start" },
        "effects": [ { "type": "buff", "target": "all", "stat": "damage", "value": 1.2 } ]
      })",
      "level_end");

  // Rule: retrigger is only allowed on level_end cards
  ExpectValidationError(
      dir, "invalid_wave_retrigger.json",
      R"({
        "id": "wave_retrigger",
        "pool": "wave",
        "retrigger": 1,
        "effects": [ { "type": "buff", "target": "all", "stat": "damage", "value": 1.2 } ]
      })",
      "level_end");

  // Rule: retrigger must be 0..3
  ExpectValidationError(
      dir, "invalid_retrigger_4.json",
      R"({
        "id": "joker_retrigger_4",
        "pool": "level_end",
        "trigger": { "on": "card_played" },
        "retrigger": 4
      })",
      "0 to 3");

  ExpectValidationError(
      dir, "invalid_retrigger_neg.json",
      R"({
        "id": "joker_retrigger_neg",
        "pool": "level_end",
        "trigger": { "on": "card_played" },
        "retrigger": -1,
        "effects": [ { "type": "coins", "value": 5 } ]
      })",
      "0 to 3");

  // Rule: retrigger must be a whole number
  ExpectLoadThrows(
      dir, "invalid_retrigger_float.json",
      R"({
        "id": "joker_retrigger_float",
        "pool": "level_end",
        "trigger": { "on": "card_played" },
        "retrigger": 1.5
      })",
      {"retrigger", "whole number"});

  // Rule: retrigger is only allowed on card_played
  ExpectValidationError(
      dir, "invalid_retrigger_wave_start.json",
      R"({
        "id": "joker_retrigger_ws",
        "pool": "level_end",
        "trigger": { "on": "wave_start" },
        "retrigger": 1,
        "effects": [ { "type": "coins", "value": 5 } ]
      })",
      "card_played");

  // Rule: coins value must be a whole number from 1 to 100
  ExpectValidationError(
      dir, "invalid_coins_0.json",
      R"({
        "id": "joker_coins_0",
        "pool": "level_end",
        "trigger": { "on": "wave_cleared" },
        "effects": [ { "type": "coins", "value": 0 } ]
      })",
      "1 to 100");

  ExpectValidationError(
      dir, "invalid_coins_101.json",
      R"({
        "id": "joker_coins_101",
        "pool": "level_end",
        "trigger": { "on": "wave_cleared" },
        "effects": [ { "type": "coins", "value": 101 } ]
      })",
      "1 to 100");

  ExpectLoadThrows(
      dir, "invalid_coins_float.json",
      R"({
        "id": "joker_coins_float",
        "pool": "level_end",
        "trigger": { "on": "wave_cleared" },
        "effects": [ { "type": "coins", "value": 5.5 } ]
      })",
      {"coins", "whole number"});

  // Rule: passive joker only allows buff and coin_mult, at least one
  ExpectValidationError(
      dir, "invalid_passive_coins.json",
      R"({
        "id": "joker_passive_coins",
        "pool": "level_end",
        "effects": [ { "type": "coins", "value": 5 } ]
      })",
      "passive");

  ExpectValidationError(
      dir, "invalid_passive_empty.json",
      R"({
        "id": "joker_passive_empty",
        "pool": "level_end",
        "effects": []
      })",
      "passive");

  // Rule: wave_start allows buff and/or coins, at least one
  ExpectValidationError(
      dir, "invalid_wave_start_coin_mult.json",
      R"({
        "id": "joker_ws_cm",
        "pool": "level_end",
        "trigger": { "on": "wave_start" },
        "effects": [ { "type": "coin_mult", "value": 1.2 } ]
      })",
      "wave_start");

  ExpectValidationError(
      dir, "invalid_wave_start_empty.json",
      R"({
        "id": "joker_ws_empty",
        "pool": "level_end",
        "trigger": { "on": "wave_start" },
        "effects": []
      })",
      "wave_start");

  // Rule: wave_cleared allows only coins, at least one
  ExpectValidationError(
      dir, "invalid_wave_cleared_buff.json",
      R"({
        "id": "joker_wc_buff",
        "pool": "level_end",
        "trigger": { "on": "wave_cleared" },
        "effects": [ { "type": "buff", "target": "all", "stat": "damage", "value": 1.2 } ]
      })",
      "wave_cleared");

  ExpectValidationError(
      dir, "invalid_wave_cleared_empty.json",
      R"({
        "id": "joker_wc_empty",
        "pool": "level_end",
        "trigger": { "on": "wave_cleared" },
        "effects": []
      })",
      "wave_cleared");

  // Rule: card_played needs retrigger 1..3 and/or coins (and no non-coins effects)
  ExpectValidationError(
      dir, "invalid_card_played_empty.json",
      R"({
        "id": "joker_cp_empty",
        "pool": "level_end",
        "trigger": { "on": "card_played" },
        "retrigger": 0,
        "effects": []
      })",
      "card_played");

  ExpectValidationError(
      dir, "invalid_card_played_buff.json",
      R"({
        "id": "joker_cp_buff",
        "pool": "level_end",
        "trigger": { "on": "card_played" },
        "retrigger": 1,
        "effects": [ { "type": "buff", "target": "all", "stat": "damage", "value": 1.5 } ]
      })",
      "card_played");

  // Rule: effect and tower filters allowed on card_played only
  ExpectValidationError(
      dir, "invalid_tower_on_wave_start.json",
      R"({
        "id": "joker_ws_tower",
        "pool": "level_end",
        "trigger": { "on": "wave_start", "tower": "archer" },
        "effects": [ { "type": "coins", "value": 5 } ]
      })",
      "card_played");

  ExpectValidationError(
      dir, "invalid_effect_on_wave_cleared.json",
      R"({
        "id": "joker_wc_effect",
        "pool": "level_end",
        "trigger": { "on": "wave_cleared", "effect": "buff" },
        "effects": [ { "type": "coins", "value": 5 } ]
      })",
      "card_played");

  // Rule: trigger.effect must be buff, level_up, merge, change_tower or coin_mult
  ExpectValidationError(
      dir, "invalid_trigger_effect_value.json",
      R"({
        "id": "joker_bad_effect_filter",
        "pool": "level_end",
        "trigger": { "on": "card_played", "effect": "coins" },
        "retrigger": 1
      })",
      "buff, level_up, merge, change_tower or coin_mult");

  // Rule: trigger.tower must be a valid tower id
  ExpectValidationError(
      dir, "invalid_trigger_tower_id.json",
      R"({
        "id": "joker_bad_tower_id",
        "pool": "level_end",
        "trigger": { "on": "card_played", "tower": "Not A Valid Id!" },
        "retrigger": 1
      })",
      "tower id");

  // Rule: unknown trigger.on is rejected with a message listing allowed values
  ExpectLoadThrows(
      dir, "invalid_unknown_trigger_on.json",
      R"({
        "id": "joker_bad_on",
        "pool": "level_end",
        "trigger": { "on": "boss_spawn" },
        "effects": [ { "type": "coins", "value": 5 } ]
      })",
      {"boss_spawn", "card_played", "wave_start", "wave_cleared"});
}

void TestGameDataTriggerTowerLinkCheck(const TempDir &dir) {
  fs::path dataRoot = dir.path / "mini_data";
  auto writeData = [&](const std::string &rel, const std::string &content) {
    dir.WriteFile((fs::path("mini_data") / rel).string(), content);
  };

  writeData("damage_types/physical.json",
            R"({ "id": "physical", "name": "Physical" })");
  writeData("towers/archer.json", R"({
    "id": "archer",
    "name": "Archer",
    "damage_type": "physical",
    "projectile_speed": 500,
    "levels": [
      { "damage": 3, "range": 120, "fire_rate": 1.5 },
      { "damage": 5, "range": 130, "fire_rate": 1.8 },
      { "damage": 8, "range": 140, "fire_rate": 2.2 }
    ]
  })");
  fs::create_directories(dataRoot / "enemies");
  fs::create_directories(dataRoot / "waves");
  fs::create_directories(dataRoot / "levels");
  fs::create_directories(dataRoot / "runs");

  writeData("cards/wave_buff.json", R"({
    "id": "wave_buff",
    "pool": "wave",
    "effects": [ { "type": "buff", "target": "archer", "stat": "damage", "value": 1.2 } ]
  })");
  writeData("cards/joker_good_tower.json", R"({
    "id": "joker_good_tower",
    "pool": "level_end",
    "trigger": { "on": "card_played", "tower": "archer" },
    "retrigger": 1,
    "effects": [ { "type": "coins", "value": 5 } ]
  })");
  writeData("cards/joker_bad_tower.json", R"({
    "id": "joker_bad_tower",
    "pool": "level_end",
    "trigger": { "on": "card_played", "tower": "ghost_tower" },
    "retrigger": 1
  })");

  std::vector<std::string> errors;
  GameData gd = LoadGameData(dataRoot.string(), errors);
  assert(gd.FindCard("joker_good_tower") != nullptr);
  assert(gd.FindCard("joker_bad_tower") == nullptr);
  assert(errors.size() == 1);
  assert(errors[0].find("ghost_tower") != std::string::npos);
}

void TestExamplesValidate(const TempDir &dir) {
  fs::path examplePath = "examples/card_joker.json";
  if (!fs::exists(examplePath))
    return;

  std::ifstream in(examplePath);
  assert(in.good());
  nlohmann::json root = nlohmann::json::parse(in);
  assert(root.contains("examples") && root["examples"].is_array());
  assert(root["examples"].size() == 4);

  std::vector<CardDef> defs;
  size_t idx = 0;
  for (const auto &item : root["examples"]) {
    std::string path = dir.WriteFile(
        "example_" + std::to_string(idx++) + ".json", item.dump(2));
    defs.push_back(LoadCardFile(path));
  }
  std::vector<std::string> errs = ValidateCards(defs);
  assert(errs.empty());
}

} // namespace

int main() {
  TempDir dir("tlh_joker_data_test");
  TestValidJokers(dir);
  TestInvalidRules(dir);
  TestGameDataTriggerTowerLinkCheck(dir);
  TestExamplesValidate(dir);
  std::cout << "joker_data_test: all checks passed\n";
  return 0;
}
