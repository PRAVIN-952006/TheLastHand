\*\*Name\*\*: Pratibha Khatri



\*\*Roll Number\*\*: 2025KUEC2081



\*\*Favorite Book/Anime/Series/Game\*\*: The entire Harry Potter series, be it the book or movies.



\*\*College Name\*\*: IIIT Kota

## Build Report

**Status:** Works

**OS and version:** Microsoft Windows 11 Home Single Language 10.0.26300

**Compiler and version:** GCC/G++ 16.2.0 (MSYS2 UCRT64)

**Problems with INSTALLATION.md:**

- Initially, my system had an older MinGW compiler.
- I installed GCC 16.2.0 using MSYS2 UCRT64 and updated the PATH.
- CMake and Ninja were installed through MSYS2.
- CMake successfully downloaded Raylib and nlohmann JSON.
- Minor CMake and compiler warnings appeared, but they did not prevent compilation.
- The game launched successfully, data validation passed, and CTest reported 1/1 tests passed.

No corrections to INSTALLATION.md were necessary.

**Build Verification:**
- CMake 4.5.2
- Ninja 1.13.2
- Compilation successful.
- Game launched successfully.
- Data validation passed.
- CTest: 1/1 tests passed.
