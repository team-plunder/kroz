# Kroz trilogy - C port (Team Plunder)
CC ?= cc
CFLAGS ?= -O2 -std=c99 -Wall -Wextra
BASE = src/screen.c src/render.c
KINGDOM = src/game.c src/levels_kingdom.c $(BASE)
CAVERNS = -DGAME_DUNGEONS=0 -DGAME_TITLE='"Caverns of Kroz - Team Plunder"'
DUNGEONS = -DGAME_DUNGEONS=1 -DGAME_TITLE='"Dungeons of Kroz - Team Plunder"'
OLD_SRC = src/game_old.c
HDRS = $(wildcard src/*.h)

# pkg-config / sdl2-config when present; override on the make command line:
#   make kroz SDL2_CFLAGS=-I/path/to/SDL2/include SDL2_LIBS="-L/path -lSDL2"
SDL2_CFLAGS ?= $(shell pkg-config --cflags sdl2 2>/dev/null || sdl2-config --cflags 2>/dev/null)
SDL2_LIBS ?= $(shell pkg-config --libs sdl2 2>/dev/null || sdl2-config --libs 2>/dev/null || echo -lSDL2)

.PHONY: all clean test
all: kroz kroz-term kroz-headless \
     caverns caverns-term caverns-headless \
     dungeons dungeons-term dungeons-headless

kroz: src/main_sdl.c src/frontend_sdl.c $(KINGDOM) $(HDRS)
	$(CC) $(CFLAGS) $(SDL2_CFLAGS) -o $@ src/main_sdl.c src/frontend_sdl.c $(KINGDOM) $(SDL2_LIBS)

kroz-term: src/main_term.c src/frontend_term.c $(KINGDOM) $(HDRS)
	$(CC) $(CFLAGS) -o $@ src/main_term.c src/frontend_term.c $(KINGDOM)

kroz-headless: src/main_headless.c src/frontend_headless.c $(KINGDOM) $(HDRS)
	$(CC) $(CFLAGS) -o $@ src/main_headless.c src/frontend_headless.c $(KINGDOM)

caverns: src/main_sdl.c src/frontend_sdl.c $(OLD_SRC) src/levels_caverns.c $(BASE) $(HDRS)
	$(CC) $(CFLAGS) $(CAVERNS) $(SDL2_CFLAGS) -o $@ src/main_sdl.c src/frontend_sdl.c $(OLD_SRC) src/levels_caverns.c $(BASE) $(SDL2_LIBS)

caverns-term: src/main_term.c src/frontend_term.c $(OLD_SRC) src/levels_caverns.c $(BASE) $(HDRS)
	$(CC) $(CFLAGS) $(CAVERNS) -o $@ src/main_term.c src/frontend_term.c $(OLD_SRC) src/levels_caverns.c $(BASE)

caverns-headless: src/main_headless.c src/frontend_headless.c $(OLD_SRC) src/levels_caverns.c $(BASE) $(HDRS)
	$(CC) $(CFLAGS) $(CAVERNS) -o $@ src/main_headless.c src/frontend_headless.c $(OLD_SRC) src/levels_caverns.c $(BASE)

dungeons: src/main_sdl.c src/frontend_sdl.c $(OLD_SRC) src/levels_dungeons.c $(BASE) $(HDRS)
	$(CC) $(CFLAGS) $(DUNGEONS) $(SDL2_CFLAGS) -o $@ src/main_sdl.c src/frontend_sdl.c $(OLD_SRC) src/levels_dungeons.c $(BASE) $(SDL2_LIBS)

dungeons-term: src/main_term.c src/frontend_term.c $(OLD_SRC) src/levels_dungeons.c $(BASE) $(HDRS)
	$(CC) $(CFLAGS) $(DUNGEONS) -o $@ src/main_term.c src/frontend_term.c $(OLD_SRC) src/levels_dungeons.c $(BASE)

dungeons-headless: src/main_headless.c src/frontend_headless.c $(OLD_SRC) src/levels_dungeons.c $(BASE) $(HDRS)
	$(CC) $(CFLAGS) $(DUNGEONS) -o $@ src/main_headless.c src/frontend_headless.c $(OLD_SRC) src/levels_dungeons.c $(BASE)

test: kroz-headless caverns-headless dungeons-headless
	sh tests/run_tests.sh

clean:
	rm -f kroz kroz-term kroz-headless \
	      caverns caverns-term caverns-headless \
	      dungeons dungeons-term dungeons-headless
	rm -rf tests/tmp
