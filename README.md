# Kingdom of Kroz — C port

[![License: GPL v2+](https://img.shields.io/badge/license-GPL--2.0--or--later-blue.svg)](COPYING)

A faithful native C99 port of **Kingdom of Kroz**, the 1987 DOS text-mode
action/adventure game by Scott Miller and Apogee Software, Ltd.

Built by **[Team Plunder](https://github.com/team-plunder)**.

![Kingdom of Kroz title screen](screenshots/title.png)

## What is this?

Kingdom of Kroz is the original Apogee game: an 80x25 CP437 text-mode dungeon
crawl where you play an archaeologist with a whip, descending through 25
puzzle-filled rooms of an ancient temple. You collect gems, keys, whips,
teleports and power-ups, fight monsters, and find the stairs to the next level.

This repository is a from-scratch C translation of the 1987 Turbo Pascal
source (`KINGDOM.PAS`, `TITLE3.INC`, `MONSTER3.INC`, `LEVELS3.INC`) that runs
natively on modern hardware — no DOSBox, no emulator, no fixed-speed timing
bugs. It reproduces the original game logic, maps, scoring, save format,
high-score table and even its quirks, while rendering a true 80x25 text screen
with the IBM VGA 8x16 font.

The shareware **Kingdom** episode (25 levels) is included. Caverns of Kroz and
Dungeons of Kroz are not yet ported.

## Screenshots

| Level 1 | Gameplay |
| --- | --- |
| ![Level 1](screenshots/level1.png) | ![Collecting gems](screenshots/gameplay.png) |

| Level 25 win | High score |
| --- | --- |
| ![Win animation](screenshots/win.png) | ![High score table](screenshots/highscore.png) |

## Features

- Complete 25-level Kingdom episode with the original layouts and monster data.
- Original object set: gems, walls, whips, stairs, chests, slow-time spells,
  invisibility rings, teleport scrolls, keys, doors, teleporters, bombs,
  monsters, the staff and the final amulet.
- Authentic scoring, gem/whip counters, difficulty levels, help screens and
  found-object hints.
- Binary-compatible save/restore (`KINGDOM.DAT`, 56 bytes) and the original
  15-entry high-score table (`KINGDOM.HS`), with name entry.
- Three frontends sharing one engine:
  - **SDL2** (`kroz`): 1280x800 resizable window, nearest-neighbour scaling,
    1-bit square-wave audio.
  - **ANSI terminal** (`kroz-term`): pure libc, runs in any 80x25 UTF-8 terminal
    using CP437-to-Unicode glyphs and 16-colour ANSI output.
  - **Headless** (`kroz-headless`): deterministic scripted runner with a
    virtual clock, for regression tests and reproducible screenshots.
- CP437 glyph table generated from the original code page; VGA 8x16 font
  compiled in.

## Building

Prebuilt Linux x86_64 binaries are attached to the [v0.1.0 release](https://github.com/team-plunder/kroz/releases/tag/v0.1.0).

Requirements:

- A C99 compiler (`gcc`, `clang`, MSVC) and `make` (or build manually).
- For the SDL2 window frontend only: SDL2 development headers and library
  (`libsdl2-dev` on Debian/Ubuntu, `SDL2-devel` on Fedora, `brew install sdl2`
  on macOS). The terminal and headless frontends have no dependencies beyond
  libc.

```sh
make            # builds kroz, kroz-term, kroz-headless
make kroz-term  # terminal frontend only
make kroz       # SDL2 frontend only
make test       # headless regression suite
make clean
```

The Makefile finds SDL2 through `pkg-config` or `sdl2-config`. Override on the
command line when needed:

```sh
make kroz SDL2_CFLAGS="-I/opt/sdl2/include" SDL2_LIBS="-L/opt/sdl2/lib -lSDL2"
```

Manual build (equivalent):

```sh
cc -O2 -std=c99 -Wall -Wextra -o kroz src/main_sdl.c src/frontend_sdl.c \
   src/game.c src/screen.c src/render.c src/levels_kingdom.c $(pkg-config --cflags --libs sdl2)
cc -O2 -std=c99 -Wall -Wextra -o kroz-term src/main_term.c src/frontend_term.c \
   src/game.c src/screen.c src/render.c src/levels_kingdom.c
cc -O2 -std=c99 -Wall -Wextra -o kroz-headless src/main_headless.c src/frontend_headless.c \
   src/game.c src/screen.c src/render.c src/levels_kingdom.c
```

Linux is the tested platform. The SDL2 frontend uses only portable SDL2 calls
and the core is strict C99; Windows and macOS builds should work with the same
sources and SDL2 installed (not tested in this environment).

## Running

```sh
./kroz          # SDL2 window
./kroz-term     # current terminal (enter the alternate screen; needs UTF-8)
./kroz-headless --script tests/smoke.txt --max-ms 120000
```

`KINGDOM.DAT` and `KINGDOM.HS` are read from and written to the current
directory. Set `KROZ_DATA_DIR=/path` to keep them elsewhere.

### Controls

| Key | Action |
| --- | --- |
| Arrow keys | Move / whip in that direction |
| `W` | Whip the eight adjacent squares |
| `T` | Teleport to a random empty square (uses a teleport scroll) |
| `S` | Save game to `KINGDOM.DAT` |
| `R` | Restore game from `KINGDOM.DAT` |
| `P` | Pause |
| `Q` | Quit |
| `U` `I` `O` / `J` `K` / `N` `M` `,` | Diagonal / cardinal movement (original layout) |

Setup prompts: `C`/`M` colour or monochrome; `S`/`F` slow or fast PC;
difficulty `N`/`E`/`M`/`H`/`A`; instructions yes/no. In-game, `N`/`Y` answers
confirmation prompts. The original deliberately ignores unknown keys with an
error beep.

## Testing

The headless frontend runs the real game loop against a virtual clock and a
scripted key stream, so the full game can be tested deterministically without a
display or audio device.

```sh
make test
```

The suite runs six scenarios and checks screenshots/text at fixed virtual
times:

- `smoke` — title, shareware notice, start of Level 1.
- `gameplay` — movement, gem pickups, save file creation.
- `restore` — restores the saved game in a fresh process.
- `even_level` — synthetic save on Level 2.
- `win` — Level 25 staff run, win animation, high-score name entry.
- `soak` — 60 seconds of idle game time for stability.

Script syntax (one event per line, time in virtual milliseconds):

```text
200 key c
1600 shot tests/out/title.ppm
8000 expect Score
60000 end
```

`key` accepts a single ASCII character or `up`, `down`, `left`, `right`,
`home`, `end`, `pgup`, `pgdn`, `space`, `enter`, `esc`, `backspace`. `type`
sends a string; `shot` dumps the 640x400 8-bit VGA framebuffer as PPM;
`expect` fails the run if the given text is not on screen; `end` exits with
status 0 (or 1 if any expectation failed). Latency/spinner loops are handled by
advancing the virtual clock in `plat_keypressed()`.

SDL2 smoke test without a display:

```sh
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout 2 ./kroz
```

## Source layout

| Path | Purpose |
| --- | --- |
| `src/game.c`, `src/game.h` | Line-by-line C translation of the Pascal game |
| `src/screen.c`, `src/screen.h` | 80x25 CP437 text-screen buffer, windows, scrolling |
| `src/render.c`, `src/render.h` | Software VGA 8x16 text renderer to RGB |
| `src/font_vga8x16.c`, `src/font8x16.h` | Compiled IBM VGA 8x16 font |
| `src/cp437_utf8.h` | CP437 glyph to UTF-8 table for the terminal frontend |
| `src/levels_kingdom.c/.h` | Generated Level 1–25 map and message data |
| `src/platform.h` | Tiny portability layer implemented by each frontend |
| `src/frontend_sdl.c`, `src/main_sdl.c` | SDL2 window, renderer, square-wave audio |
| `src/frontend_term.c`, `src/main_term.c` | ANSI/UTF-8 terminal frontend |
| `src/frontend_headless.c`, `src/main_headless.c` | Scripted headless frontend |
| `tools/gen_levels.py` | Extracts maps/monsters/messages from `original/kingdom/` |
| `tools/gen_font.py` | Converts `src/vga8x16.f16` to a C table |
| `tools/gen_cp437.py` | Generates `src/cp437_utf8.h` |
| `original/kingdom/` | Original Turbo Pascal source files (provenance) |
| `tests/` | Headless scripts and regression runner |

## Provenance and licence

This is an unofficial source port. The original game is
Copyright (C) 1987, 2009 Apogee Software, Ltd., written by Scott Miller, with
source prepared for public release in 2009 by Joe Siegler. The Pascal source
files in `original/kingdom/` carry an explicit GNU GPL v2-or-later notice; this
port is a derivative work and is released under the same licence,
**GPL-2.0-or-later** (see `COPYING` and `NOTICE`).

The IBM VGA 8x16 font data is public-domain IBM PC bitmap font data via the
`vga-text-mode-fonts` collection (`VGA8.F16`). `original/KROZ-README.txt` and
`original/KROZ-TRILOGY-README.txt` are the original release documents, included
unmodified for historical context.

Kroz and Kingdom of Kroz are trademarks of their respective owners. This
project is not affiliated with or endorsed by Apogee Software, Ltd.

## Team Plunder

Team Plunder revives software that modern machines can no longer run and
publishes the results as source. First build: Kingdom of Kroz.
^ hey argent, this isn't the *only* thing we do, hopefully there's more to come. (honestly just did this to be marked as a contributor I could have just emailed you)
