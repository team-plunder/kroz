# Kroz trilogy — C port

[![License: GPL v2+](https://img.shields.io/badge/license-GPL--2.0--or--later-blue.svg)](COPYING)

A faithful native C99 port of the **Kroz trilogy** — **Kingdom of Kroz**
(1987), **Dungeons of Kroz** (1988) and **Caverns of Kroz** (1989) — the
80x25 CP437 text-mode action/adventure games by Scott Miller and Apogee
Software, Ltd.

Built by **[Team Plunder](https://github.com/team-plunder)**.

![Kingdom of Kroz title screen](screenshots/title.png)

## What is this?

Three complete 80x25 CP437 dungeon crawls where you play an archaeologist with
a whip, descending through puzzle-filled levels, collecting gems, keys, whips,
teleports and power-ups, fighting monsters and finding the stairs to the next
level.

This repository is a from-scratch C translation of the 2009 Turbo Pascal
source release that runs natively on modern hardware — no DOSBox, no
emulator, no fixed-speed timing bugs. It reproduces the original game logic,
maps, generated rooms, object sets, scoring, save formats, high-score tables
and even the episode quirks, while rendering a true 80x25 text screen with the
IBM VGA 8x16 font.

| Episode | Levels | Binaries | Save files | Notes |
| --- | --- | --- | --- | --- |
| **Kingdom of Kroz** (1987) | 25 | `kroz`, `kroz-term`, `kroz-headless` | `KINGDOM.DAT`, `KINGDOM.HS` | Original shareware episode; 25 fixed layouts. |
| **Dungeons of Kroz** (1988) | 30 | `dungeons`, `dungeons-term`, `dungeons-headless` | `DUNGEONS.DAT`, `DUNGEONS.HS` | 16 fixed layouts + 14 placement-table rooms; Save/Restore ask Y/N confirmation. |
| **Caverns of Kroz** (1989) | 40 | `caverns`, `caverns-term`, `caverns-headless` | `CAVERNS.DAT`, `CAVERNS.HS` | 21 fixed layouts + 19 placement-table rooms; Save/Restore are immediate. |

## Screenshots

| Kingdom of Kroz | Caverns of Kroz | Dungeons of Kroz |
| --- | --- | --- |
| ![Kingdom title](screenshots/title.png) | ![Caverns title](screenshots/caverns_title.png) | ![Dungeons title](screenshots/dungeons_title.png) |
| ![Kingdom Level 1](screenshots/level1.png) | ![Caverns Level 1](screenshots/caverns_level1.png) | ![Dungeons Level 1](screenshots/dungeons_level1.png) |
| ![Kingdom gameplay](screenshots/gameplay.png) | ![Caverns gameplay](screenshots/caverns_gameplay.png) | ![Dungeons gem pickup](screenshots/dungeons_gameplay.png) |

Also included: `screenshots/win.png` (Kingdom win animation),
`screenshots/highscore.png` (high-score table).

## Features

- All three episodes — 95 levels total: Kingdom 25, Dungeons 30, Caverns 40.
- Original fixed layouts plus the runtime `DF` placement-table room generator
  for Caverns and Dungeons, with the original object counts (33 Kingdom,
  32 Dungeons, 23 Caverns).
- Authentic object behaviour per episode: gems, walls, whips, stairs, chests,
  slow/speed/invisibility spells, teleport scrolls, keys, doors, teleporters,
  bombs, monsters, lava, pits, trees/rivers/forest, tunnels and the final
  Staff/Amulet.
- Per-episode scoring, gem/whip counters, difficulty levels, help screens,
  found-object hints, monster movement and PC-speaker sound effects.
- Binary-compatible 56-byte save/restore per episode and the original 15-entry
  high-score tables with name entry (`KINGDOM.HS`, `CAVERNS.HS`,
  `DUNGEONS.HS`).
- Nine binaries, three per episode, sharing the same engines:
  - **SDL2**: 1280x800 resizable window, nearest-neighbour pixel scaling,
    1-bit square-wave audio (`kroz`, `caverns`, `dungeons`).
  - **ANSI terminal**: pure libc, runs in an 80x25 UTF-8 terminal using
    CP437-to-Unicode glyphs and 16-colour ANSI output (`*-term`).
  - **Headless**: deterministic scripted runner with a virtual clock, for
    regression tests and reproducible screenshots (`*-headless`).
- CP437 glyph table generated from the original code page; IBM VGA 8x16 font
  compiled in.

## Building

Prebuilt Linux x86_64 binaries are attached to the
[v0.2.0 release](https://github.com/team-plunder/kroz/releases/tag/v0.2.0).

Requirements:

- A C99 compiler (`gcc`, `clang`, MSVC) and `make` (or build manually).
- For the SDL2 window frontends only: SDL2 development headers and library
  (`libsdl2-dev` on Debian/Ubuntu, `SDL2-devel` on Fedora, `brew install sdl2`
  on macOS). The terminal and headless frontends have no dependencies beyond
  libc.

```sh
make            # builds all nine binaries
make test       # headless regression suite for all three episodes
make clean
```

Useful partial targets:

```sh
make kroz kroz-term kroz-headless
make caverns caverns-term caverns-headless
make dungeons dungeons-term dungeons-headless
```

The Makefile finds SDL2 through `pkg-config` or `sdl2-config`. Override on the
command line when needed:

```sh
make SDL2_CFLAGS="-I/opt/sdl2/include" SDL2_LIBS="-L/opt/sdl2/lib -lSDL2"
```

Manual build examples (equivalent to the Makefile rules):

```sh
# Kingdom engine
cc -O2 -std=c99 -Wall -Wextra -o kroz src/main_sdl.c src/frontend_sdl.c \
   src/game.c src/levels_kingdom.c src/screen.c src/render.c \
   $(pkg-config --cflags --libs sdl2)

# Caverns / Dungeons share src/game_old.c, compiled with GAME_DUNGEONS=0/1
cc -O2 -std=c99 -Wall -Wextra -DGAME_DUNGEONS=0 \
   -DGAME_TITLE='"Caverns of Kroz - Team Plunder"' \
   -I/path/to/SDL2/include -o caverns src/main_sdl.c src/frontend_sdl.c \
   src/game_old.c src/levels_caverns.c src/screen.c src/render.c -lSDL2
cc -O2 -std=c99 -Wall -Wextra -DGAME_DUNGEONS=1 \
   -DGAME_TITLE='"Dungeons of Kroz - Team Plunder"' \
   -I/path/to/SDL2/include -o dungeons src/main_sdl.c src/frontend_sdl.c \
   src/game_old.c src/levels_dungeons.c src/screen.c src/render.c -lSDL2
```

Linux is the tested platform. The SDL2 frontends use only portable SDL2 calls
and the core is strict C99; Windows and macOS builds should work with the same
sources and SDL2 installed (not tested in this environment).

## Running

```sh
./kroz          # Kingdom SDL2 window
./caverns       # Caverns SDL2 window
./dungeons      # Dungeons SDL2 window
./caverns-term  # terminal frontend (uses the alternate screen; needs UTF-8)
./kroz-headless --script tests/smoke.txt --max-ms 120000
```

Save files and high scores are read from and written to the current directory
(`KINGDOM.DAT`/`KINGDOM.HS`, `CAVERNS.DAT`/`CAVERNS.HS`,
`DUNGEONS.DAT`/`DUNGEONS.HS`). Set `KROZ_DATA_DIR=/path` to keep them
elsewhere.

### Controls

| Key | Action |
| --- | --- |
| Arrow keys | Move |
| `W` | Whip the eight adjacent squares |
| `T` | Teleport to a random empty square (uses a teleport scroll) |
| `S` | Save game (Dungeons asks Y/N first; Caverns saves immediately) |
| `R` | Restore game (Dungeons asks Y/N first; Caverns restores immediately) |
| `P` | Pause |
| `Q` | Quit (asks Y/N) |
| `U` `I` `O` / `J` `K` / `N` `M` `,` | Diagonal / cardinal movement (original PCjr layout) |

Setup prompts: `C`/`M` colour or monochrome; `S`/`F` slow or fast PC;
difficulty `N`/`E`/`M`/`H`/`A` in Kingdom, `N`/`E`/`A` in Caverns and Dungeons;
instructions `Y`/`N`. In the older episodes, pressing `R` at the "Press any
key to continue" prompt enables the original randomized mix-up mode. In-game,
`N`/`Y` answers confirmation prompts. The original deliberately ignores
unknown keys with an error beep.

## Testing

The headless frontends run the real game loop against a virtual clock and a
scripted key stream, so the full games can be tested deterministically without
a display or audio device.

```sh
make test
```

The suite runs 17 headless scenarios across the three episodes:

- **Kingdom** — `smoke` (title/shareware/Level 1), `gameplay` (movement, gem
  pickups, save), `restore` (saved game in a fresh process), `even_level`
  (synthetic Level 2 save), `win` (Level 25 staff run, win animation,
  high-score entry), `soak` (60 seconds idle), `quit` (quit prompt and
  farewell screen).
- **Caverns** — `caverns_smoke` (setup, title, shareware notice, Level 1),
  `caverns_gameplay` (movement, whip, immediate save), `caverns_restore`
  (restore in a fresh process without a confirmation prompt),
  `caverns_level40` (synthetic save on Level 40, restore message, map load),
  `caverns_quit` (quit prompt and farewell screen).
- **Dungeons** — `dungeons_smoke` (setup, title, shareware notice, Level 1),
  `dungeons_gameplay` (gem pickup flash, Save and Restore Y/N prompts),
  `dungeons_restore` (fresh-process restore with prompt), `dungeons_level30`
  (synthetic save on Level 30, map load), `dungeons_quit` (quit prompt and
  farewell screen).

Synthetic saves are 56-byte native `SaveData` records written by the
`mk_save` helper in `tests/run_tests.sh`.

Script syntax (one event per line, time in virtual milliseconds):

```text
200 key c
600 shot tests/out/caverns_title.ppm
12000 key space
12600 expect Score
13000 end
```

`key` accepts a single ASCII character or `up`, `down`, `left`, `right`,
`home`, `end`, `pgup`, `pgdn`, `space`, `enter`, `esc`, `backspace`. `type`
sends a string; `shot` dumps a 1280x800 24-bit PPM of the VGA text screen
(2x 640x400); `expect` fails the run if the given text is not on screen; `end`
exits with status 0 (or 1 if any expectation failed). Latency/spinner loops are
handled by advancing the virtual clock in `plat_keypressed()`.

SDL2 smoke test without a display:

```sh
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout 2 ./kroz
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout 2 ./caverns
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout 2 ./dungeons
```

## Source layout

| Path | Purpose |
| --- | --- |
| `src/game.c`, `src/game.h` | Line-by-line C translation of Kingdom of Kroz |
| `src/game_old.c` | Shared Caverns/Dungeons engine compiled with `-DGAME_DUNGEONS=0/1` |
| `src/screen.c`, `src/screen.h` | 80x25 CP437 text-screen buffer, windows, scrolling |
| `src/render.c`, `src/render.h` | Software VGA 8x16 text renderer to RGB |
| `src/font_vga8x16.c`, `src/font8x16.h` | Compiled IBM VGA 8x16 font |
| `src/cp437_utf8.h` | CP437 glyph to UTF-8 table for the terminal frontend |
| `src/levels_kingdom.c/.h` | Generated Level 1–25 map and message data |
| `src/levels_caverns.c/.h` | Generated Caverns maps and placement-table strings |
| `src/levels_dungeons.c/.h` | Generated Dungeons maps and placement-table strings |
| `src/platform.h` | Tiny portability layer implemented by each frontend |
| `src/frontend_sdl.c`, `src/main_sdl.c` | SDL2 window, renderer, square-wave audio |
| `src/frontend_term.c`, `src/main_term.c` | ANSI/UTF-8 terminal frontend |
| `src/frontend_headless.c`, `src/main_headless.c` | Scripted headless frontend |
| `tools/gen_levels.py` | Extracts Kingdom maps/monsters/messages from `original/kingdom/` |
| `tools/gen_levels_old.py` | Extracts Caverns/Dungeons maps and DF tables from `original/` |
| `tools/gen_font.py` | Converts `src/vga8x16.f16` to a C table |
| `tools/gen_cp437.py` | Generates `src/cp437_utf8.h` |
| `original/kingdom/` | Original Turbo Pascal source files (provenance) |
| `original/caverns/` | Original Turbo Pascal source files (provenance) |
| `original/dungeons/` | Original Turbo Pascal source files (provenance) |
| `tests/` | Headless scripts and regression runner |

## Provenance and licence

This is an unofficial source port. The original games are
Copyright (C) 1987, 2009 Apogee Software, Ltd., written by Scott Miller, with
source prepared for public release in 2009 by Joe Siegler. The Pascal source
files in `original/kingdom/`, `original/caverns/` and `original/dungeons/`
carry an explicit GNU GPL v2-or-later notice; this port is a derivative work
and is released under the same licence, **GPL-2.0-or-later** (see `COPYING`
and `NOTICE`).

The IBM VGA 8x16 font data is public-domain IBM PC bitmap font data via the
`vga-text-mode-fonts` collection (`VGA8.F16`). `original/KROZ-README.txt` and
`original/KROZ-TRILOGY-README.txt` are the original release documents, included
unmodified for historical context.

Kroz and Kingdom of Kroz are trademarks of their respective owners. This
project is not affiliated with or endorsed by Apogee Software, Ltd.

## Team Plunder

Team Plunder revives software that modern machines can no longer run and
publishes the results as source. First build: the Kroz trilogy.

^ hey argent, this isn't the *only* thing we do, hopefully there's more to come. (honestly just did this to be marked as a contributor I could have just emailed you)
