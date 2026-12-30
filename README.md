# Chess Engine

C++ chess engine project.

## Folder Structure

- `src/` - C++ source code
  - `engine/` - Board, pieces, rules, clock and notation
  - `ai/` - Computer player, coach and game review
  - `ui/` - Window, screens and drawing
- `assets/` - Files the game loads: piece images and fonts
- `art/` - Original Aseprite drawing of the pieces, not loaded by the game
- `windows/` - The playable Windows game and its build script
- `archive/old-version/` - The game before the pixel-art design
- `test/` - Tests (empty for now)
- `build/` - Temporary build files, not in git

## Build on Windows

Install Visual Studio with the "Desktop development with C++" workload, then run
`windows\build.bat`. It downloads raylib, builds `windows\chess.exe` and copies the assets.
