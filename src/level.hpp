#pragma once
#include <string>
#include <vector>

// A level is one JSON file in data/levels/. See the examples/ folder
// ("Submitting a level"). This file does not depend on raylib, so the validator
// can run without a window.

struct Vec2 {
  float x = 0, y = 0;
};

// The game window is fixed, so level coordinates are in these pixels.
constexpr int kWorldW = 960;
constexpr int kWorldH = 540;

// Validation limits (tune here, the README quotes them).
constexpr float kMinSlotToPath = 40.0f;  // slot centre to nearest path line
constexpr float kMinSlotSpacing = 40.0f; // slot centre to other slot centre
constexpr int kMinSlots = 4;
constexpr int kMaxSlots = 20;
constexpr int kMaxPathPoints = 50;

// A place where a tower stands, and the tower that is there when the level
// starts.
struct SlotDef {
  Vec2 pos;
  std::string tower; // tower id (data/towers)
};

struct LevelDef {
  std::string id;   // unique, [a-z0-9_-], used by --preview
  std::string name; // shown to the player
  std::string author = "unknown";
  std::string file;          // where it was loaded from (for messages)
  int bg[3] = {47, 107, 58}; // background colour, 0-255 each
  std::vector<Vec2> path;    // waypoints, in walking order
  std::vector<SlotDef>
      slots; // the fixed tower points, each with its starting tower
  int startLives = 10;
  std::string waves =
      "default"; // id of the wave set (data/waves) this level plays
};

// Loads one level file. Throws std::runtime_error with a message that starts
// with the file name if the file is missing or malformed.
LevelDef LoadLevel(const std::string &file);

// Loads every *.json under dir (including subfolders), sorted by file path.
// Files that fail to load are skipped and described in `errors`.
std::vector<LevelDef> LoadAllLevels(const std::string &dir,
                                    std::vector<std::string> &errors);

// Checks levels against the rules in the examples/ folder. Returns one readable
// message per problem ("file: what is wrong"). If `valid` is not null it
// receives the levels that have no problems (a duplicate id invalidates the
// later file).
std::vector<std::string> ValidateLevels(const std::vector<LevelDef> &levels,
                                        std::vector<LevelDef> *valid = nullptr);
