#pragma once
#include <map>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "card.hpp"
#include "enemy.hpp"
#include "game_data.hpp"
#include "level.hpp"
#include "path.hpp"
#include "run.hpp"
#include "tower.hpp"
#include "wave.hpp"

// CONTRACT: GameState, the single source of truth for one run (several levels
// in a row).
//
//   * Systems read and change it through the functions in game.hpp,
//   tower_system.hpp,
//     card_system.hpp, wave_system.hpp and enemy_system.hpp.
//   * UI code only READS it, and acts through the commands PressStart, PickCard
//   and ChooseTower.
//
// Phases:
//
//   Ready ──PressStart──▶ Wave ──wave cleared, more waves──▶ WaveReward ──card
//   resolved──▶ Ready (next wave)
//                          │ └──last wave cleared───────────▶ LevelReward ─card
//                          resolved──▶ next level (Ready), or Won └──lives
//                          reach 0────────────────▶ Lost
//
// Ready waits for the player at the start of every level and before every wave,
// so they can look at the map.
enum class Phase { Ready, Wave, WaveReward, LevelReward, Won, Lost };

struct Slot {
  Vec2 pos; // centre, from the level file
  std::optional<Tower>
      tower; // set at level start; the tower point is never empty in the MVP
};

// A picked card that still needs the player to choose towers (level_up, merge,
// change_tower).
struct PendingPick {
  std::string cardId;
  int effect =
      -1; // index of the effect that waits for towers; -1 = nothing pending
  std::vector<int>
      slots; // towers chosen so far for that effect (merge needs two)
  bool Active() const { return effect >= 0; }
};

// A joker the player holds. `counter` is reserved for growing jokers (a later
// task).
struct HeldJoker {
  std::string id;
  int counter = 0;
};

struct GameState {
  // Starts level 0 of `run`.
  GameState(const GameData &data, const RunDef &run, unsigned seed);
  // Enemies point at `path`, so a GameState must never be copied or moved.
  GameState(const GameState &) = delete;
  GameState &operator=(const GameState &) = delete;

  // --- fixed for the whole run ---
  const GameData &data;
  const RunDef &run;

  // --- current level (changed by StartLevel) ---
  int levelIndex = 0; // index into run.levels
  const LevelDef *level = nullptr;
  const WaveSet *waves = nullptr;
  Path path;

  // --- progress ---
  Phase phase = Phase::Ready;
  int lives = 0;         // set from level->startLives by StartLevel; Lost at 0
  int wave = 0;          // index into waves->waves: running now, or next to run
  int coins = 0;         // earned per kill, stored only (the shop is post-MVP)
  float coinMult = 1.0f; // from coin_mult effects

  // --- the map ---
  std::vector<Slot> slots;
  std::vector<Enemy> enemies; // alive enemies, spawn order
  SpawnerState spawner;       // reset by StartWave()

  // --- cards ---
  std::vector<std::string>
      offered;         // card ids on offer (WaveReward / LevelReward)
  PendingPick pending; // a picked card waiting for tower choices
  std::string
      pendingJoker; // a new joker picked while all slots are full, waiting for
                    // the player to choose which joker to replace; "" = none
  std::vector<HeldJoker>
      jokers; // jokers held (at most kMaxJokers, copies allowed), in pick order
  StatMods globalMods;                      // buffs with target "all"
  std::map<std::string, StatMods> typeMods; // buffs per tower id
  StatMods waveGlobalMods; // wave-only buffs with target "all", cleared when a
                           // wave ends
  std::map<std::string, StatMods> waveTypeMods; // wave-only buffs per tower id

  std::mt19937 rng; // all randomness uses this, so a seed replays a run

  int TotalWaves() const {
    return waves ? static_cast<int>(waves->waves.size()) : 0;
  }
};
