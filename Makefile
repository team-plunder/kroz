# Kingdom of Kroz - C port (Team Plunder)
CC ?= cc
CFLAGS ?= -O2 -std=c99 -Wall -Wextra
CORE = src/game.c src/screen.c src/render.c src/levels_kingdom.c
HEADLESS_SRC = src/main_headless.c src/frontend_headless.c $(CORE)
TERM_SRC = src/main_term.c src/frontend_term.c $(CORE)
SDL_SRC = src/main_sdl.c src/frontend_sdl.c $(CORE)
HDRS = $(wildcard src/*.h)

# pkg-config / sdl2-config when present; override on the make command line:
#   make kroz SDL2_CFLAGS=-I/path/to/SDL2/include SDL2_LIBS="-L/path -lSDL2"
SDL2_CFLAGS ?= $(shell pkg-config --cflags sdl2 2>/dev/null || sdl2-config --cflags 2>/dev/null)
SDL2_LIBS ?= $(shell pkg-config --libs sdl2 2>/dev/null || sdl2-config --libs 2>/dev/null || echo -lSDL2)

.PHONY: all clean test
all: kroz kroz-term kroz-headless

kroz: $(SDL_SRC) $(HDRS)
	$(CC) $(CFLAGS) $(SDL2_CFLAGS) -o $@ $(SDL_SRC) $(SDL2_LIBS)

kroz-term: $(TERM_SRC) $(HDRS)
	$(CC) $(CFLAGS) -o $@ $(TERM_SRC)

kroz-headless: $(HEADLESS_SRC) $(HDRS)
	$(CC) $(CFLAGS) -o $@ $(HEADLESS_SRC)

test: kroz-headless
	sh tests/run_tests.sh

clean:
	rm -f kroz kroz-term kroz-headless
	rm -rf tests/tmp
