/* main_headless.c - build line:
 *   gcc -O2 -o kroz-headless src/main_headless.c src/frontend_headless.c \
 *       src/game.c src/screen.c src/render.c src/levels_kingdom.c
 */
#include "frontend_headless.h"
#include "game.h"
#include "platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    const char *script = NULL;
    int max_ms = 0;
    unsigned seed = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--script") && i + 1 < argc) script = argv[++i];
        else if (!strcmp(argv[i], "--max-ms") && i + 1 < argc) max_ms = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--seed") && i + 1 < argc) seed = (unsigned)strtoul(argv[++i], NULL, 0);
        else {
            fprintf(stderr, "usage: %s --script FILE [--max-ms N] [--seed N]\n", argv[0]);
            return 2;
        }
    }
    if (!script) {
        fprintf(stderr, "usage: %s --script FILE [--max-ms N] [--seed N]\n", argv[0]);
        return 2;
    }
    headless_configure(script, max_ms, seed);
    plat_init();
    game_run();
    plat_shutdown();
    fprintf(stderr, "kroz-headless: done, shots=%d failures=%d\n", headless_shots(), headless_failures());
    return headless_failures() ? 1 : 0;
}
