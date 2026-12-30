/* main_sdl.c - SDL2 window frontend for Kingdom of Kroz. */
#include "game.h"
#include "platform.h"

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    plat_init();
    game_run();
    plat_shutdown();
    return 0;
}
