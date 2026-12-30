/* main_term.c - ANSI terminal frontend for Kingdom of Kroz. */
#include "game.h"
#include "platform.h"

int main(void)
{
    plat_init();
    game_run();
    plat_shutdown();
    return 0;
}
