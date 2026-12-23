cmake_minimum_required(VERSION 3.15)
project(the_last_hand CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# --- Dependencies -----------------------------------------------------------
# Pinned versions so everyone builds the same thing, whatever their OS.
# If raylib / nlohmann_json are already installed on your system (for example
# `pacman -S raylib nlohmann-json`), they are used. Otherwise they are
# downloaded and built automatically (needs git and an internet connection).
include(FetchContent)

find_package(raylib 5.5 QUIET)
if (NOT raylib_FOUND)
    message(STATUS "raylib not found on system, fetching v5.5")
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG 5.5
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(raylib)
endif()

find_package(nlohmann_json 3.11 QUIET)
if (NOT nlohmann_json_FOUND)
    message(STATUS "nlohmann_json not found on system, fetching v3.11.3")
    FetchContent_Declare(json
        GIT_REPOSITORY https://github.com/nlohmann/json.git
        GIT_TAG v3.11.3
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(json)
endif()

# --- Game code (a library, so the game and the tests share it) ----------------
# New .cpp files are added to this list.
add_library(tlh_core STATIC
    # data loading and validation (no raylib needed)
    src/common.cpp
    src/data.cpp
    src/level.cpp
    src/tower.cpp
    src/card.cpp
    src/damage_type.cpp
    src/run.cpp
    src/wave.cpp
    src/game_data.cpp
    # rendering helpers
    src/assets.cpp
    src/path.cpp
    src/view.cpp
    # game objects and tracks (see the headers in src/)
    src/enemy.cpp
    src/enemy_system.cpp
    src/tower_system.cpp
    src/card_system.cpp
    src/joker_system.cpp
    src/wave_system.cpp
    src/game.cpp
    src/ui.cpp)

target_include_directories(tlh_core PUBLIC src)
target_link_libraries(tlh_core PUBLIC raylib nlohmann_json::nlohmann_json)

if (MSVC)
    target_compile_options(tlh_core PRIVATE /W4)
else()
    # raymath.h triggers -Wmissing-field-initializers when raylib is fetched
    # (not installed system-wide); it is harmless, so silence it.
    target_compile_options(tlh_core PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
endif()

# --- The game ---------------------------------------------------------------
add_executable(the_last_hand src/main.cpp)
target_link_libraries(the_last_hand PRIVATE tlh_core)

# --- Tests ----------------------------------------------------------------------
# `ctest` checks that every data file is valid. Contributors: add your own tests
# here (a tests/ folder with a small program that links tlh_core is a good start).
enable_testing()
add_test(NAME data_valid COMMAND the_last_hand --validate WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# Binaries go straight into build/ on every platform/generator.
set_target_properties(the_last_hand PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# `cmake --build build --target run` starts the game from the project root,
# so the data/ and assets/ folders are found.
add_custom_target(run
    COMMAND the_last_hand
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    DEPENDS the_last_hand)
