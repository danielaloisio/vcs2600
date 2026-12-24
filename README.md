# vcs2600

Atari 2600 emulator in C++17, using SDL2 and CMake.

## Building

Dependencies: a C++17 compiler, CMake 3.16+ and SDL2.

```sh
# Ubuntu/Debian:  sudo apt install build-essential cmake libsdl2-dev
# Fedora:         sudo dnf install gcc-c++ cmake SDL2-devel
# macOS:          brew install cmake sdl2
# Windows:        Visual Studio with C++ and CMake, plus Git

cmake -S . -B build
cmake --build build --config Release
```

If SDL2 is not installed, CMake downloads its source and builds it along with the project.

## Running

```sh
./build/vcs2600              # Chuva de Meteoros, the bundled game
./build/vcs2600 game.bin     # your own ROM (.bin or .a26)
```

With Visual Studio the executable is at `build\Release\vcs2600.exe`.
You can also drag a ROM onto the window.

## Controls

| Key | Action |
|---|---|
| Arrow keys, Space | Player 1 |
| W A S D, Left Ctrl | Player 2 |
| F1 / F2 | Select / Reset |
| F3 | Paddle (mouse moves, click fires) |
| F4 | Color / black and white |
| F5 / F9 | Save / load state (in memory) |
| F6 / F7 | Player 1 / 2 difficulty |
| F8 | Flicker reduction |
| F10 | Power-cycle the console |
| F11 | Fullscreen |
| P / M / Esc | Pause / mute / quit |

Game controllers recognized by SDL also work.

## Tests

```sh
ctest --test-dir build --output-on-failure -C Release
```

## Code

- `src/cpu.*`: 6507 processor, cycle-accurate
- `src/vcs.*`: video and sound (TIA), RAM, timer and I/O ports (RIOT)
- `src/cart.*`: 2K/4K, F8, F6, F4 (with or without Superchip), FA, E0, E7, FE and 3F cartridges
- `src/main.cpp`: window, audio and input with SDL2
- `roms/`: Chuva de Meteoros, ROM and Assembly source

## Limitations

Cartridges with special chips (DPC, ARM) are not supported. TIA timing is
approximate for some effects, such as mid-line HMOVE.
