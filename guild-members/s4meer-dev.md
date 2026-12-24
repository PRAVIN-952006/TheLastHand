**Name**: Sameer

**Roll Number**: 2510030059

**Favorite Book/Anime/Series/Game**: Anime - Death Note

**College Name**: KLH University

**Build report**:

**Status**: Works

**OS and version**: Windows 11 Home Single Language 26H2 (build 26300.10251, 64-bit)

**Compiler and version**: GCC 16.2.0 (MinGW-w64 x86_64-ucrt-posix-seh, WinLibs r3) with CMake 4.4.4, Ninja 1.13.2, and git 2.55.0.windows.3

**Problems with INSTALLATION.md** (steps that are wrong, missing or unclear, and what fixes them; write "none" if there were none):
- Step 1 lists only Visual Studio and MSYS2 for Windows. Installing WinLibs (`BrechtSanders.WinLibs.POSIX.UCRT`) via `winget` also works cleanly and bundles CMake and Ninja (so `cmake -B build` picked Ninja automatically).
- Step 3/4 notes `0xc0000139` when MinGW's `bin` is not first on `PATH`, though even without `C:\MinGW\bin` installed, another app on `PATH` (`pgsql\bin`) shadowed `libwinpthread-1.dll` and caused `ctest` to fail with `0xc0000139`. Putting WinLibs `mingw64\bin` first on `PATH` for the session fixed it immediately.

Verified from the project root after prepending `mingw64\bin` to `PATH`:
- `cmake -B build` + `cmake --build build`: 52/52 steps compiled cleanly (fetching raylib 5.5 and nlohmann/json 3.11.3).
- `.\build\the_last_hand.exe`: opened the game map window (`level 1/3`, `wave 1/5`, `lives 12`, `coins 0`).
- `.\build\the_last_hand.exe --validate`: `OK: 3 levels, 1 runs, 13 enemies, 3 towers, 3 damage types, 12 wave cards, 4 level-end cards, 3 wave sets valid`.
- `ctest --test-dir build --output-on-failure`: `1/1` (`data_valid`) passed.
