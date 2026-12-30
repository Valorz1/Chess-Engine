# Chess Engine

A pixel-art chess game for Windows, written in C++17 with raylib. Play against the computer, a coach that explains your moves, or a friend on the same PC.

| Playing against the coach | The coach warning about a blunder |
|:---:|:---:|
| ![Board in the middle of a game, with the coach's comments and the move list beside it](docs/screenshots/game.png) | ![The coach marks a knight move as a blunder and offers to take it back](docs/screenshots/coach.png) |
| **The review of a finished game** | **The main menu** |
| ![Game review showing a brilliant queen sacrifice, the advantage graph and graded moves](docs/screenshots/analysis.png) | ![Main menu with opponent, side, level and clock options](docs/screenshots/menu.png) |

## Features

- **All the rules:** castling, en passant, promotion, check, checkmate, stalemate and draws
- **Computer opponent:** Easy, Medium and Hard
- **Coach:** grades every move, explains mistakes, offers to take them back and gives hints
- **Chess clock:** 3+2, 5+0, 10+0 or 15+10 (minutes + seconds per move)
- **Game review:** a graph of who was better, accuracy for both sides, and a count of each type of move
- **Analysis board:** try your own ideas from any position

## Play

Download this repository (**Code > Download ZIP**), extract it, and run `windows\chess.exe`. Keep the `assets` folder next to it. Windows may warn about an unknown publisher because the program is not signed.

Drag a piece, or click it and then click where it should go.

| Key | Action |
|---|---|
| U or Left | Undo |
| F | Flip the board |
| R | Restart |
| Esc | Cancel a selection, or go to the menu |
| Left, Right, Home, End | Step through the moves in a game review |

## Build on Windows

Install Visual Studio with the "Desktop development with C++" workload, then run `windows\build.bat`. It downloads raylib, builds `windows\chess.exe` and copies the assets.

## Build on Linux

Install g++ and [raylib 5.5](https://github.com/raysan5/raylib/releases/tag/5.5), then run this from the main folder:

```sh
g++ -std=c++17 -O2 src/main.cpp src/*/*.cpp -o chess -lraylib -lpthread -ldl -lm
./chess
```

## Tests

The tests count every possible line of play from seven positions and compare the totals with the [published counts](https://www.chessprogramming.org/Perft_Results). This checks castling, en passant, promotion, check and undo.

On Windows, run `windows\build.bat test`. On Linux, run:

```sh
g++ -std=c++17 -O2 tests/perft.cpp src/engine/*.cpp -o perft && ./perft
```

## What I changed

The first version had a plain blue and grey design, which is kept in `archive/old-version/`. I then gave the game its own pixel-art style:

- Piece images instead of symbols from a font
- A wooden board with a frame, and a new set of colours that matches the pieces
- Pixel fonts, and square panels, buttons and move badges
- Marked corners on pieces that can be captured
- A light tray that makes captured pieces easier to see
- A script that builds the game with Visual Studio

## How I built it

I studied [Stockfish](https://github.com/official-stockfish/Stockfish), a leading open-source engine, to learn how chess engines work, then wrote my own simpler version. No Stockfish code is used here.

I used AI tools to help with debugging and error handling, and to explain ideas I was stuck on.

- **Board:** an array of 64 squares, with a history of moves so any move can be undone.
- **Rules:** the engine generates every possible move, then removes those that leave the king in check.
- **Computer player:** alpha-beta search that looks one move deeper each time until its time runs out, with a hash table to reuse positions it has already searched.
- **Pieces:** a base `Piece` class, with a subclass for each type of piece.

## Folder structure

- `src/` - C++ source code
  - `engine/` - board, pieces, rules, clock and notation
  - `ai/` - computer player, coach and game review
  - `ui/` - window, screens and drawing
- `tests/` - automated tests
- `assets/` - piece images and fonts that the game loads
- `art/` - the Aseprite file of the pieces, not loaded by the game
- `windows/` - the playable game and its build script
- `archive/old-version/` - the game before the pixel-art design
- `docs/` - screenshots for this page

## Credits

- [raylib](https://www.raylib.com) for the window, drawing and input.
- Jersey 10 and Jersey 15 fonts, under the licence in `assets/Jersey-LICENSE.txt`.

## Asset Credits

### Chess Piece Sprites

The chess piece sprites used in this project were created by [**Telepastelic**](https://telepastelic.itch.io/chess-pieces-sprite-set).

- Asset: [Chess Pieces - Sprite Set](https://telepastelic.itch.io/chess-pieces-sprite-set)
- Creator: [Telepastelic](https://telepastelic.itch.io/)
- License: [Creative Commons Attribution-NonCommercial-ShareAlike 4.0 (CC BY-NC-SA 4.0)](https://creativecommons.org/licenses/by-nc-sa/4.0/)

Full credit goes to the original creator for the chess piece artwork.

## Future improvements

- [ ] Add a CMake build file to this repository
- [ ] Add sounds for moves, captures and check
- [ ] Add resign and offer-draw buttons
- [ ] Save games as PGN files and open them again for review
- [ ] Let the player choose between different boards and piece sets
- [ ] Add more openings to the opening book
- [ ] Make the computer stronger by improving how it scores a position
- [ ] Add online play between two computers

## License

The code is licensed under the Apache License 2.0; see `LICENSE`. Third-party assets retain their respective licences.