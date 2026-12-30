/* game_old.c - faithful C port of CAVERNS OF KROZ and DUNGEONS OF KROZ.
 * Original Pascal (c) 1987, 2009 Apogee Software, Ltd., GPL-2.0-or-later.
 * Build with -DGAME_DUNGEONS=0 for CAVERNS (original/caverns/CAVERNS.PAS,
 * TITLE1.INC, MONSTERS.INC, LEVELS.INC) or -DGAME_DUNGEONS=1 for DUNGEONS
 * (original/dungeons/DUNGEONS.PAS, TITLE.INC, MONSTERS.INC, LEVELS2.INC).
 */
#include "game.h"
#include "platform.h"
#include "screen.h"

#ifndef GAME_DUNGEONS
#define GAME_DUNGEONS 0
#endif

#if GAME_DUNGEONS
#include "levels_dungeons.h"
#define LEVEL_COUNT DUNGEONS_LEVEL_COUNT
#define OBJECTS DUNGEONS_OBJECTS
#define BOTTOM 30
#define TMAX 7
#define PLAYER 40
#define MIXUP_RANGE 28
#define GAME_LEVEL_ROWS dungeons_level_rows
#define GAME_DF dungeons_df
#define HS_FILENAME "DUNGEONS.HS"
#define DAT_FILENAME "DUNGEONS.DAT"
#else
#include "levels_caverns.h"
#define LEVEL_COUNT CAVERNS_LEVEL_COUNT
#define OBJECTS CAVERNS_OBJECTS
#define BOTTOM 40
#define TMAX 6
#define PLAYER 31
#define MIXUP_RANGE 38
#define GAME_LEVEL_ROWS caverns_level_rows
#define GAME_DF caverns_df
#define HS_FILENAME "CAVERNS.HS"
#define DAT_FILENAME "CAVERNS.DAT"
#endif

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- object codes (CAVERNS.PAS / DUNGEONS.PAS const block) ---- */
enum {
    OBJ_NULL = 0, SLOW = 1, MEDIUM = 2, FAST = 3, BLOCK = 4, WHIP = 5,
    STAIRS = 6, CHEST = 7, SLOWTIME = 8, GEM = 9, INVISIBLE = 10,
    TELEPORT = 11, KEY = 12, DOOR = 13, WALL = 14, SPEEDTIME = 15,
    TRAP = 16, RIVER = 17, POWER = 18, FOREST = 19, TREE = 20, BOMB = 21,
    LAVA = 22, PIT = 23, STAFF_AMULET = 24, TUNNEL = 25, FREEZE = 26,
    ARTIFACT = 27, QUAKE = 28, IBLOCK = 29, IWALL = 30, IDOOR = 31,
    STOP = 32
};

#define XTOP 65
#define YTOP 24
#define XBOT 2
#define YBOT 2
#define XSIZE 64
#define YSIZE 23

/* CP437 glyph codes used by the original */
#define CH_PLAYER 1
#define CH_BLOCK 178
#define CH_WALL 219
#define CH_DOOR 236
#define CH_STAIRS 240

static uint8_t pf[70][30];          /* play field, indexed [x][y] */
static uint8_t sx[1001], sy[1001];
static uint8_t mx[1001], my[1001];
static uint8_t fx[1001], fy[1001];

static int score, gems, whips, teleports, keys, difficulty, level;
static int gem_color, whip_power;
#if GAME_DUNGEONS
static int art_color, px_old, py_old;
#endif
static int px, py, bc, bb;
static int skip_time, snum, mnum, fnum;
static int tm[TMAX + 1];
static int stime, mtime, ftime;
static int xdir, ydir;
static int c1;                      /* 9 = colour, 15 = monochrome */
static int fast_pc, mix_up, restart;
static uint64_t found_set;

/* snapshot taken whenever a level begins (I_* in Pascal) */
static int i_score, i_gems, i_whips, i_teleports, i_keys, i_whip_power;
static int i_difficulty, i_px, i_py;
static uint64_t i_found_set;

typedef struct {
    char name[16];
    int32_t high_score;
    int32_t high_level;
} HSRecord;

typedef struct {
    int32_t s_level, s_score, s_gems, s_whips, s_teleports, s_keys;
    int32_t s_whip_power, s_difficulty, s_px, s_py;
    uint64_t s_found_set;
    int32_t s_mixup;
} SaveData;

/* ------------------------------------------------------------------ */
/* small helpers                                                       */
/* ------------------------------------------------------------------ */

static int rnd(int n) { return n > 0 ? (int)(plat_rng() % (unsigned)n) : 0; }
static void msleep(int ms) { if (ms > 0) plat_delay_ms(ms); }
static void snd(int hz) { plat_sound(hz); }
static void nosound_(void) { plat_nosound(); }
static void wch(int ch) { scr_putc((uint8_t)ch); }
static void w(const char *s) { scr_puts(s); }
static void wln(const char *s) { scr_puts(s); scr_newline(); }
static void at(int x, int y) { scr_gotoxy(x, y); }
static void print_at(int x, int y, const char *s) { at(x, y); w(s); }

static void col(int n) { if (c1 == 9) scr_textcolor(n); else scr_textcolor(7); }
static void colran(int n) { scr_textcolor(n); }
static void bak(int n) { if (c1 == 9) scr_textbackground(n); else scr_textbackground(0); }
static void bor(int n) { (void)n; }

static void ck(void) { while (plat_keypressed()) (void)plat_readkey(); }

static int has_found(int obj) { return (found_set >> obj) & 1ULL; }
static void set_found(int obj) { found_set |= (1ULL << obj); }

static void reset_monster_arrays(void)
{
    memset(sx, 0, sizeof(sx)); memset(sy, 0, sizeof(sy));
    memset(mx, 0, sizeof(mx)); memset(my, 0, sizeof(my));
    memset(fx, 0, sizeof(fx)); memset(fy, 0, sizeof(fy));
}

static void print_num(int y, int num)
{
    char b[32];
    at(70, y); w("       ");
    snprintf(b, sizeof(b), "%d", num);
    if (y == 2 && score > 0) strcat(b, "0");
    if (y == 11 && whip_power > 3) {
        char t[40];
        snprintf(t, sizeof(t), "+%s", b);
        strcpy(b, t);
    }
    at(73 - (int)strlen(b) / 2, y);
    w(b);
}

static void restore_border(void);

static void flash(int x, int y, const char *msg)
{
    int counter = 0;
    ck();
    for (;;) {
        counter++;
        if (counter > 15) counter = 1;
        colran(counter);
        print_at(x, y, msg);
        if (plat_keypressed()) break;
    }
    restore_border();
}

/* forward declarations */
static void border(void);
static void update_info(void);
static void add_score(int what);
static void high_score(int play_again);
static void dead(void);
static void won(void);
static void player_move(void);
static void move_slow(void);
static void move_medium(void);
static void move_fast(void);
static void load_level(int lvl);
static void display_playfield(void);
static void title(void);
static void init_screen(void);
static void screen_setup(void);
static void create_playfield(void);
static void convert_format(int lvl);

/* ------------------------------------------------------------------ */
/* sounds and animations                                               */
/* ------------------------------------------------------------------ */

static void footstep(void)
{
    for (int x = 1; x <= 23; x++) snd(rnd(550) + 350);
    nosound_();
    msleep(120);
    for (int x = 1; x <= 30; x++) snd(rnd(50) + 150);
    nosound_();
}

static void grab_sound(void)
{
    for (int x = 1; x <= 65; x++) snd(rnd(1000) + 1000);
    nosound_();
}

static void block_sound(void)
{
    for (int x = 150; x >= 35; x--) { snd(x); msleep(1); }
    nosound_();
}

static void none_sound(void)
{
    for (int x = 1; x <= 5; x++) {
        snd(400); msleep(10); nosound_(); msleep(10);
        snd(700); msleep(10); nosound_(); msleep(10);
    }
}

static void static_sound(void)
{
    for (int x = 1; x <= 15; x++) bor(rnd(16));
    bor(1);
    for (int x = 1; x <= 25; x++) {
        switch (rnd(2)) {
        case 0: {
            int n = rnd(60) + 10;
            for (int y = 1; y <= n; y++) snd(rnd(4000) + 3000);
            break;
        }
        default:
            nosound_();
            msleep(rnd(30));
            break;
        }
    }
    nosound_();
}

static void play_tone(int start, int stop, int speed)
{
    if (start <= stop) {
        for (int x = start; x <= stop; x++) { snd(x); msleep(speed); }
    } else {
        for (int x = start; x >= stop; x--) { snd(x); msleep(speed); }
    }
    nosound_();
}

/* ------------------------------------------------------------------ */
/* info panel                                                          */
/* ------------------------------------------------------------------ */

static void update_info(void)
{
    bak(7);
    scr_textcolor(4);
    print_num(2, score);
    print_num(5, level);
    if (gems > 9) {
        print_num(8, gems);
    } else {
        scr_textcolor(20);
        print_num(8, gems);
        scr_textcolor(4);
    }
    print_num(11, whips);
    print_num(14, teleports);
    print_num(17, keys);
    scr_textbackground(0);
}

static void add_score(int what)
{
    switch (what) {
#if GAME_DUNGEONS
    case 1: case 2: case 3: score += what; break;
    case 4: case 14: if (score > 2) score -= 2; break;
    case 5: score += 1; break;
    case 6: score += level * 5; break;
    case 7: score += 10 + (level / 2); break;
    case 9: score += (level / 2) + 1; break;
    case 10: score += 25; break;
    case 11: score += 2; break;
    case 15: score += 5; break;
    case 16: if (score > 5) score -= 5; break;
    case 22: if (score > 100) score += 100; break;
    case 20: if (score > level) score -= (level / 2); break;
#else
    case 1: case 2: case 3: score += what; break;
    case 4: case 14: if (score > 2) score -= 2; break;
    case 5: score += 1; break;
    case 6: score += level * 5; break;
    case 7: score += 10 + (level / 2); break;
    case 8: score += 1; break;
    case 9: score += (level / 2) + 1; break;
    case 10: score += 25; break;
    case 11: score += 2; break;
    case 13: score += 2; break;
    case 15: score += 5; break;
    case 16: if (score > 5) score -= 5; break;
    case 18: score += 5; break;
    case 21: score += 1; break;
    case 22: if (score > 100) score += 100; break;
    case 20: if (score > level) score -= (level / 2); break;
#endif
    default: break;
    }
    update_info();
}

/* ------------------------------------------------------------------ */
/* setup screens                                                       */
/* ------------------------------------------------------------------ */

static void screen_setup(void)
{
    char ch;
    scr_textbackground(0);
    scr_clrscr();
    bb = 0; bc = 0;
    flash(1, 10, "Color or Monochrome (C/M)?");
    ch = (char)plat_readkey();
    if (toupper((unsigned char)ch) == 'M') {
        /* textmode(BW80) clears and switches to mono; C1=15 disables col()/bak() colours */
        scr_reset();
        c1 = 15;
    } else {
        c1 = 9;
    }
    scr_clrscr();
    at(9, 17); scr_textcolor(7);
    w("If you have an older PC (like an XT model) choose \"S\" for Slow.");
    at(10, 19);
    w("If you have a PC AT, 80386 chip, etc., choose \"F\" for Fast.");
    at(32, 21);
#if GAME_DUNGEONS
    w("(Default = Slow)");
#else
    w("Default = Slow");
#endif
    flash(29, 14, "Slow or Fast PC (S/F)?");
    ch = (char)plat_readkey();
    fast_pc = (toupper((unsigned char)ch) == 'F');
    scr_clrscr();
}

static void border(void)
{
    at(1, 24);
    bc = rnd(8) + 8;
    bb = rnd(7) + 1;
    col(bc); bak(bb);
    for (int i = 1; i <= 66; i++) {
        at(i, 25); wch(CH_BLOCK);
        at(i, 1); wch(CH_BLOCK);
    }
    for (int i = 2; i <= 24; i++) {
        at(1, i); wch(CH_BLOCK);
        at(66, i); wch(CH_BLOCK);
    }
    bak(0);
}

static void restore_border(void)
{
    at(4, 25);
    col(bc); bak(bb);
    for (int x = 1; x <= 28; x++) { wch(CH_BLOCK); wch(CH_BLOCK); }
    bak(0);
}

static void init_screen(void)
{
    restart = 0;
    score = 0;
    level = 1;
#if GAME_DUNGEONS
    switch (difficulty) {
    case 8: gems = 10; break;
    case 5: gems = 3; break;
    case 2: gems = 0; break;
    default: gems = 0; break;
    }
    whips = 1;
#else
    gems = 10;
    whips = 10;
#endif
    teleports = 0;
    keys = 0;
    whip_power = 2;
    found_set = 0;
    if (mix_up) {
#if GAME_DUNGEONS
        level = 4;
        teleports = 5;
        keys = 1;
#else
        level = 5;
        teleports = 8;
        keys = 0;
#endif
        gems = 30;
        whips = 15;
        found_set = (OBJECTS >= 63) ? ~0ULL : ((1ULL << (OBJECTS + 1)) - 1ULL);
    }
    px = rnd(XSIZE) + XBOT;
    py = rnd(YSIZE) + YBOT;
    stime = fast_pc ? 10 : 3;
    mtime = fast_pc ? 8 : 2;
    ftime = fast_pc ? 6 : 1;
    skip_time = 0;
    for (int x = 1; x <= TMAX; x++) tm[x] = -1;
    tm[1] = 5; tm[2] = 6; tm[3] = 7;
    if (c1 == 9) {
        scr_window(67, 1, 80, 25);
        bak(1);
        scr_clrscr();
        scr_window(1, 1, 80, 25);
    }
    col(14);
    print_at(71, 1, "Score");
    print_at(71, 4, "Level");
    print_at(71, 7, "Gems");
    print_at(71, 10, "Whips");
    print_at(69, 13, "Teleports");
    print_at(71, 16, "Keys");
    col(11); bak(4);
    print_at(70, 19, "OPTIONS");
    bak(1);
    at(70, 20); col(15); w("W"); col(7); w("hip");
    at(70, 21); col(15); w("T"); col(7); w("eleport");
    at(70, 22); col(15); w("P"); col(7); w("ause");
    at(70, 23); col(15); w("Q"); col(7); w("uit");
    at(70, 24); col(15); w("S"); col(7); w("ave");
    at(70, 25); col(15); w("R"); col(7); w("estore");
}

/* ------------------------------------------------------------------ */
/* title screen (TITLE3.INC)                                           */
/* ------------------------------------------------------------------ */

static void title(void)
{
    char ch;
    int x;
    nosound_();
#if GAME_DUNGEONS
    ck();
    bak(1); bor(4);
#else
    bak(0);
#endif
    scr_clrscr();
#if GAME_DUNGEONS
    at(25, 6); col(15);
#else
    at(26, 6); col(15);
#endif
    w("An Apogee Software Production");
#if GAME_DUNGEONS
    at(25, 7); col(15);
#else
    at(26, 7); col(15);
#endif
    for (x = 1; x <= 29; x++) wch(196);
    at(1, 9); col(11);
#if GAME_DUNGEONS
    wln("  In your search for the priceless Staff within the mystical Dungeons of Kroz");
    wln("  you have stumbled upon a secret passage leading deep into the Earth.   With");
    wln("  your worn lantern you descend into the misty depths,  sweat beading on your");
    wln("  forehead as you anticipate the peril that awaits. Undoubtedly, the Staff is");
    wln("  guarded by unspeakable dangers.  So armed only with a single whip and great");
    wln("                  courage, you decide to journey downward...");
#else
    wln("  In your search for the priceless Amulet within the ancient Caverns of Kroz,");
    wln("  you have stumbled upon a secret passage leading deep into the Earth.   With");
    wln("  your worn lantern you descend into the misty depths,  sweat beading on your");
    wln("  forehead as you realize the peril that awaits.   If this is really the path");
    wln("  leading into the great underground caverns you'll find unimaginable wealth.");
    at(23, scr_wherey());
    wln("But only if you can reach it alive!");
#endif
    at(1, 17); col(10);
    w("         Use the cursor keys to move yourself (");
    col(14); bak(4); wch(CH_PLAYER); col(10); bak(1);
    wln(") through the caverns.");
    wln("            Use your whip (press W) to destroy all nearby creatures.");
    wln("       You are on your own to discover what other mysteries await--some");
    wln("                           helpful, others deadly...");
    col(14);
    at(13, 22);
    w("Are you a "); col(15); w("N"); col(14);
    w("ovice, an "); col(15); w("E"); col(14);
    w("xperienced or an "); col(15); w("A"); col(14);
    w("dvanced player?");
    colran(28); wch(219);
#if GAME_DUNGEONS
    snd(220); msleep(100); nosound_();
#endif
    do {
        do {
#if GAME_DUNGEONS
            at(32, 3);
            colran(rnd(16)); w("DUNGEONS OF KROZ"); msleep(50);
#else
            at(33, 3);
            colran(rnd(16)); w("CAVERNS OF KROZ"); msleep(50);
#endif
        } while (!plat_keypressed());
        ch = (char)plat_readkey();
        snd(300); msleep(100); nosound_();
#if GAME_DUNGEONS
    } while (!(ch == '\r' || toupper((unsigned char)ch) == 'N' || ch == ' ' ||
               toupper((unsigned char)ch) == 'E' || toupper((unsigned char)ch) == 'A'));
#else
    } while (!(toupper((unsigned char)ch) == 'N' || ch == ' ' ||
               toupper((unsigned char)ch) == 'E' || toupper((unsigned char)ch) == 'A'));
#endif
    snd(700); msleep(100); nosound_();
    at(13, 22); col(0);
    for (x = 1; x <= 28; x++) w("  ");
    colran(30);
    switch (toupper((unsigned char)ch)) {
    case 'N': case ' ':
#if GAME_DUNGEONS
    case '\r':
#endif
        difficulty = 8; at(37, 22); w("NOVICE"); break;
    case 'E':
        difficulty = 5; at(34, 22); w("EXPERIENCED"); break;
    case 'A':
        difficulty = 2; at(36, 22); w("ADVANCED"); break;
    default: break;
    }
    ck();
    at(20, 25); col(0);
    w("Would you like game instructions (Y/N)?");
    do {
#if GAME_DUNGEONS
        at(32, 3); colran(rnd(16)); w("DUNGEONS OF KROZ"); msleep(50);
#else
        at(33, 3); colran(rnd(16)); w("CAVERNS OF KROZ"); msleep(50);
#endif
    } while (!plat_keypressed());
    ch = (char)plat_readkey();
    if (toupper((unsigned char)ch) == 'Y') {
        bak(0);
        bor(2);
        scr_clrscr();
        at(34, 2); col(11); wln("INSTRUCTIONS");
        at(34, 3); col(15); wln("------------");
        wln("");
        col(9);
#if GAME_DUNGEONS
        w("  The Dungeons of Kroz is a game of exploration and survival.  Your journey will");
        w("take you through 30 very dangerous dungeon levels,  each riddled with diabolical");
#else
        w("  The Caverns of Kroz is a game of exploration and survival.   Your journey will");
        w("take you through 40 very dangerous dungeon levels,  each riddled with diabolical");
#endif
        w("traps and hideous creatures.   Hidden in the deepest dungeon  lies the priceless");
        wln("staff, your quest.");
        w("  The dungeons contain dozens of treasures,  spells,  traps and other mysteries.");
        w("Touching an object for the first time will reveal a little of its identity,  but");
        w("it will be left to you to decide how best to use it or avoid it.                ");
        w("  When a creature touches you it will vanish,  taking with it a few of your gems");
        w("that you have collected. If you have no gems then the creature will instead take");
        w("your life!  Whips can be used to kill nearby creatures, but they are better used");
        wln("to smash through crumbled walls and forest terrain.");
        wln("  PCjr players can use");
        wln("the alternate cursor                 U I O      ( NW N NE )");
        wln("pad instead of the cursor             J K       (   W E   )");
        wln("keys to move your man, and           N M ,      ( SW S SE )");
        wln("the four normal cursor keys.");
        w("  It's a good idea to save your game at every new level,  therefore,  if you die");
        wln("you can easily restore the game at that level and try again.");
        wln("  Have fun and good-luck...");
        at(27, 25); col(12);
        w("Press any key to continue.");
        ch = (char)plat_readkey(); ck();
        mix_up = (toupper((unsigned char)ch) == 'R');
    } else {
        snd(150); msleep(100); nosound_();
        at(1, 25); scr_clreol();
        at(27, 25); col(12);
        w("Press any key to continue.");
        do {
#if GAME_DUNGEONS
            at(32, 3); colran(rnd(16)); w("DUNGEONS OF KROZ"); msleep(50);
#else
            at(33, 3); colran(rnd(16)); w("CAVERNS OF KROZ"); msleep(50);
#endif
        } while (!plat_keypressed());
        ch = (char)plat_readkey();
        mix_up = (toupper((unsigned char)ch) == 'R');
    }
    bak(0); bor(4); scr_clrscr(); col(11);
    at(1, 1);
#if GAME_DUNGEONS
    wln("DUNGEONS OF KROZ is a SHAREWARE product.");
#else
    wln("CAVERNS OF KROZ is a SHAREWARE product.");
#endif
    wln("");
    wln("If you enjoy this game you are asked by the author to please send a check");
    wln("of $5 (five dollars) to Scott Miller (author).  This minimal amount will");
    wln("help compensate the many months of work that went into this game, and will");
    wln("encourage the author to create more games.");
    wln("");
    wln("Also, for an extra $15 you can order the two sequels to this game,");
#if GAME_DUNGEONS
    wln("CAVERNS OF KROZ and KINGDOM OF KROZ.  These games feature 65 new levels");
    wln("to explore, as well as unique goals.  Please include an extra $2 to");
    wln("cover postage and diskettes when ordering.");
#else
    wln("DUNGEONS OF KROZ and KINGDOM OF KROZ.  These games feature dozens of all");
    wln("new levels to explore, as well as unique goals.  Please include an");
    wln("extra $2 to cover postage and diskettes when ordering.");
#endif
    wln("");
    col(15);
    wln("Please make checks payable to:");
    wln("");
    wln("   Scott Miller");
    wln("   4206 Mayflower Drive");
    wln("   Garland, TX    75043");
    wln("");
    col(11);
    wln("Also call (214) 240-0614 if you have any questions.");
    wln("");
    wln("Enjoy the game...");
    wln("");
    wln("Scott Miller");
    msleep(10000);
    ck();
    bak(4);
    at(1, 25);
    scr_insline();
    at(22, 25);
    col(0);
    w("Press any key to begin your descent.");
    while (!plat_keypressed()) { /* wait */ }
    ck();
    bak(0); bor(1); scr_clrscr();
}

/* ------------------------------------------------------------------ */
/* high score table and shareware catalog                              */
/* ------------------------------------------------------------------ */

static void hs_defaults(HSRecord hs[15])
{
    memset(hs, 0, sizeof(HSRecord) * 15);
#if GAME_DUNGEONS
    strcpy(hs[0].name, "Scott Miller"); hs[0].high_score = 3420; hs[0].high_level = 11;
    strcpy(hs[1].name, "Mr. Spock");    hs[1].high_score = 994;  hs[1].high_level = 2;
#else
    strcpy(hs[0].name, "Scott Miller"); hs[0].high_score = 8420; hs[0].high_level = 22;
    strcpy(hs[1].name, "Kroz");         hs[1].high_score = 714;  hs[1].high_level = 6;
    strcpy(hs[2].name, "The Thief");    hs[2].high_score = 99;   hs[2].high_level = 2;
    strcpy(hs[3].name, "Floyd");        hs[3].high_score = 2;    hs[3].high_level = 1;
#endif
    for (int x = (GAME_DUNGEONS ? 2 : 4); x < 15; x++) {
        strcpy(hs[x].name, "-----"); hs[x].high_score = 0; hs[x].high_level = 0;
    }
}

static const char *data_file(const char *name, char *buf, size_t cap)
{
    const char *dir = getenv("KROZ_DATA_DIR");
    if (dir && *dir) snprintf(buf, cap, "%s/%s", dir, name);
    else snprintf(buf, cap, "%s", name);
    return buf;
}

static int hs_write(HSRecord hs[15])
{
    char path[1024];
    FILE *f = fopen(data_file(HS_FILENAME, path, sizeof(path)), "wb");
    if (!f) return -1;
    size_t n = fwrite(hs, sizeof(HSRecord), 15, f);
    fclose(f);
    return n == 15 ? 0 : -1;
}

static int hs_read(HSRecord hs[15])
{
    char path[1024];
    FILE *f = fopen(data_file(HS_FILENAME, path, sizeof(path)), "rb");
    if (!f) return -1;
    size_t n = fread(hs, sizeof(HSRecord), 15, f);
    fclose(f);
    if (n != 15) return -1;
    for (int i = 0; i < 15; i++) {
        hs[i].name[15] = 0;
        if (hs[i].high_score < 0 || hs[i].high_level < 0) return -1;
    }
    return 0;
}

/* kind: 0 = Quit during play, 1 = high score after death, 2 = completed game */
static void farewell(int kind)
{
    bak(0); col(15); bor(0);
    scr_clrscr();
#if GAME_DUNGEONS
    if (kind == 2) {
        at(1, 2); wln("Congratulations for completing DUNGEONS OF KROZ!");
    } else if (kind == 1) {
        at(14, 2); wln("DUNDEONS OF KROZ");
    } else {
        at(14, 2); wln("DUNGEONS OF KROZ");
    }
    at(8, 3); wln("An Apogee Software Production");
    at(kind == 0 ? 13 : 14, 4); wln("Have a nice day...");
#else
    if (kind == 2) {
        at(1, 2); wln("Congratulations for completing of CAVERNS OF KROZ!");
    } else if (kind == 1) {
        at(15, 2); wln("CAVERNS OF KROZ");
    } else {
        at(14, 2); wln("CAVERNS OF KROZ");
    }
    at(kind == 1 ? 9 : 7, 3); wln("An Apogee Software Production");
    at(14, 4); wln("Have a nice day...");
#endif
    ck();
    /* Present the farewell screen before tearing down the window; the
     * original left it on the DOS text screen after HALT. */
    plat_delay_ms(20);
    plat_present();
    plat_delay_ms(1000);
    plat_shutdown();
    exit(0);
}

/* Read a line on screen (Turbo Pascal readln with buflen 15, cursor block). */
static void read_name(char *buf, int maxlen, int x, int y)
{
    int len = 0;
    buf[0] = 0;
    for (;;) {
        int k = plat_readkey();
        if (k == '\r' || k == '\n') break;
        if (k == 8 || k == 127) {
            if (len > 0) {
                len--;
                at(x, y);
                for (int i = 0; i < len; i++) wch(buf[i]);
                for (int i = len; i < maxlen; i++) wch(' ');
                at(x + len, y);
                buf[len] = 0;
            }
            continue;
        }
        if (k >= 32 && k < 127 && len < maxlen) {
            buf[len++] = (char)k;
            buf[len] = 0;
            wch(k);
        }
    }
}

static void high_score(int play_again)
{
    HSRecord hs[15];
    char ch;
    int x, place, stop;
    ck();
    scr_window(2, 2, 65, 24);
    scr_textbackground(0);
    scr_clrscr();
    scr_window(1, 1, 80, 25);
#if !GAME_DUNGEONS
    border();
#endif
    if (hs_read(hs) != 0) {
        hs_defaults(hs);
        hs_write(hs);
    }
    col(9);
    at(26, 3);
#if GAME_DUNGEONS
    w("DUNGEONS OF KROZ");
#else
    w("CAVERNS OF KROZ");
#endif
    col(11);
    at(16, 5); w("NAME");
    at(33, 5); w("HIGH SCORE");
    at(49, 5); w("LEVEL");
    place = 1;
    stop = 0;
    do {
        if (score > hs[place - 1].high_score) stop = 1;
        place++;
        if (!stop && place > 15) place = 100;
    } while (!(stop || place > 15));
    place--;
    if (place < 16) {
        for (x = 15; x >= place; x--) hs[x - 1] = hs[x - 2];
        hs[place - 1].name[0] = 0;
        hs[place - 1].high_score = score;
        hs[place - 1].high_level = level;
    }
    for (x = 1; x <= 15; x++) {
        char b[32];
        if (x & 1) col(14); else col(10);
        at(13, x + 6);
        snprintf(b, sizeof(b), "%2d", x); w(b);
        at(16, x + 6); w(hs[x - 1].name);
        at(36, x + 6);
        snprintf(b, sizeof(b), "%d", hs[x - 1].high_score); w(b);
        if (hs[x - 1].high_score > 0) w("0");
        at(50, x + 6);
        snprintf(b, sizeof(b), "%d", hs[x - 1].high_level); w(b);
    }
    ck();
    if (place < 16) {
        bak(4);
        at(16, place + 6);
        for (x = 0; x < 15; x++) wch(' ');
        col(4); bak(7);
        at(15, 23);
        w("Enter your name then press <enter>.");
        col(15);
        bak(4);
        at(16, place + 6);
        read_name(hs[place - 1].name, 15, 16, place + 6);
        hs_write(hs);
    }
    bak(0);
    at(15, 23);
    w("                                   ");
    reset_monster_arrays();
    ch = 'N';
    if (play_again) {
        flash(14, 25, "Do you want to play another game (Y/N)?");
        ch = (char)plat_readkey();
    } else {
        flash(21, 25, "Press any key to continue.");
    }
    if (play_again && toupper((unsigned char)ch) != 'N') {
        restart = 1;
    } else {
        farewell(play_again ? 1 : 2);
    }
}

static void won(void)
{
    border();
    ck();
    col(16); bak(bb);
#if GAME_DUNGEONS
    print_at(14, 1, "YOUR QUEST FOR THE STAFF WAS SUCCESSFUL!");
#else
    print_at(13, 1, "YOUR QUEST FOR THE AMULET WAS SUCCESSFUL!");
#endif
    bak(0);
    high_score(0);
}

/* ------------------------------------------------------------------ */
/* death                                                               */
/* ------------------------------------------------------------------ */

static void dead(void)
{
    if (gems > 9) scr_textcolor(4);
    else { gems = 0; scr_textcolor(20); }
    bak(7);
    at(71, 8);
    w("     ");
    {
        char b[32];
        snprintf(b, sizeof(b), "%d", gems);
        at(73 - (int)strlen(b) / 2, 8);
        w(b);
    }
    scr_textbackground(0);
    for (int x = 150; x >= 5; x--) {
        at(px, py);
        scr_textcolor(x);
        bak(rnd(8));
        wch(CH_PLAYER);
        snd(x * x);
    }
    nosound_();
    ck();
    col(16); bak(bb);
    print_at(26, 1, "YOU HAVE DIED!!");
    bak(0);
    do {
        colran(rnd(16));
        at(px, py);
        wch('*');
        print_at(21, 25, "Press any key to continue.");
    } while (!plat_keypressed());
    border();
    high_score(1);
}

/* ------------------------------------------------------------------ */
/* level generation and display                                        */
/* ------------------------------------------------------------------ */

static void new_gem_color(void)
{
    do {
        gem_color = rnd(15) + 1;
        if (c1 == 15 && (gem_color == 1 || gem_color == 9)) gem_color = 11;
    } while (gem_color == 8);
#if GAME_DUNGEONS
    do {
        art_color = rnd(15) + 1;
        if (c1 == 15 && (art_color == 1 || art_color == 9)) art_color = 11;
    } while (art_color == 8 || art_color == gem_color);
#endif
}

static void parse_field(int parsed[OBJECTS + 1])
{
    const char *s = GAME_DF[level];
    char fetch[4];
    int slot = 0;
    for (int counter = 1; counter <= OBJECTS; counter++) {
        int k;
        for (k = 0; k < 3; k++) fetch[k] = (s && s[slot + k]) ? s[slot + k] : ' ';
        fetch[3] = 0;
        slot += 3;
        int st = 0;
        while (fetch[st] == ' ' && st < 3) st++;
        parsed[counter] = atoi(fetch + st);
    }
}

static void create_playfield(void)
{
    int parsed[OBJECTS + 1];
    snum = mnum = fnum = 0;
    reset_monster_arrays();
    new_gem_color();
    for (int x = XBOT; x <= XTOP; x++)
        for (int y = YBOT; y <= YTOP; y++) pf[x][y] = 0;
    pf[px][py] = PLAYER;
    parse_field(parsed);
    for (int obj = 1; obj <= OBJECTS; obj++) {
        if (parsed[obj] <= 0) continue;
        for (int loop = 1; loop <= parsed[obj]; loop++) {
            int done = 0;
            do {
                int xs = rnd(XSIZE) + XBOT;
                int ys = rnd(YSIZE) + YBOT;
                if (pf[xs][ys] == 0) {
                    pf[xs][ys] = (uint8_t)obj;
                    done = 1;
                    if (obj == 1) { snum++; sx[snum] = (uint8_t)xs; sy[snum] = (uint8_t)ys; }
                    if (obj == 2) { mnum++; mx[mnum] = (uint8_t)xs; my[mnum] = (uint8_t)ys; }
                    if (obj == 3) { fnum++; fx[fnum] = (uint8_t)xs; fy[fnum] = (uint8_t)ys; }
                }
            } while (!done);
        }
    }
}

static void convert_format(int lvl)
{
    const char *const *rows;
    snum = mnum = fnum = 0;
    reset_monster_arrays();
    new_gem_color();
    if (lvl < 1 || lvl > LEVEL_COUNT || !GAME_LEVEL_ROWS[lvl][0]) return;
    rows = GAME_LEVEL_ROWS[lvl];
    for (int yl = 1; yl <= YSIZE; yl++) {
        const char *row = rows[yl - 1];
        for (int xl = 1; xl <= XSIZE; xl++) {
            char c = row[xl - 1];
            int x = xl + 1, y = yl + 1;
            switch (c) {
            case ' ': pf[x][y] = 0; break;
            case '1': snum++; sx[snum] = (uint8_t)x; sy[snum] = (uint8_t)y; pf[x][y] = 1; break;
            case '2': mnum++; mx[mnum] = (uint8_t)x; my[mnum] = (uint8_t)y; pf[x][y] = 2; break;
            case '3': fnum++; fx[fnum] = (uint8_t)x; fy[fnum] = (uint8_t)y; pf[x][y] = 3; break;
            case 'X': pf[x][y] = 4; break;
            case 'W': pf[x][y] = 5; break;
            case 'L': pf[x][y] = 6; break;
            case 'C': pf[x][y] = 7; break;
            case 'S': pf[x][y] = 8; break;
            case '+': pf[x][y] = 9; break;
            case 'I': pf[x][y] = 10; break;
            case 'T': pf[x][y] = 11; break;
            case 'K': pf[x][y] = 12; break;
            case 'D': pf[x][y] = 13; break;
            case '#': pf[x][y] = 14; break;
            case 'F': pf[x][y] = 15; break;
            case '.': pf[x][y] = 16; break;
            case 'R': pf[x][y] = 17; break;
            case 'Q': pf[x][y] = 18; break;
            case '/': pf[x][y] = 19; break;
            case '\\': pf[x][y] = 20; break;
            case 'B': pf[x][y] = 21; break;
            case 'V': pf[x][y] = 22; break;
            case '=': pf[x][y] = 23; break;
            case 'A': pf[x][y] = 24; break;
#if GAME_DUNGEONS
            case 'U': pf[x][y] = 25; break;
            case 'Z': pf[x][y] = 26; break;
            case '*': pf[x][y] = 27; break;
            case 'E': pf[x][y] = 28; break;
            case ';': pf[x][y] = 29; break;
            case ':': pf[x][y] = 30; break;
            case '`': pf[x][y] = 31; break;
            case '-': pf[x][y] = 32; break;
#endif
            case 'P':
                pf[x][y] = PLAYER; px = x; py = y; break;
            default:
                pf[x][y] = (uint8_t)c; break;
            }
        }
    }
}

static void display_playfield(void)
{
    for (int xl = XBOT; xl <= XTOP; xl++) {
        for (int yl = YBOT; yl <= YTOP; yl++) {
            int o = pf[xl][yl];
            if (o <= 0) continue;
            at(xl, yl);
            switch (o) {
            case 1: scr_textcolor(12); wch(142); break;
            case 2: scr_textcolor(10); wch(153); break;
            case 3: scr_textcolor(c1); wch(234); break;
            case 4: scr_textcolor(6); wch(178); break;
            case 5: scr_textcolor(15); wch(244); break;
            case 6: scr_textbackground(7); scr_textcolor(16); wch(240); bak(0); break;
            case 7: scr_textcolor(14); bak(4); wch(15); bak(0); break;
            case 8: scr_textcolor(11); wch(232); break;
            case 9: scr_textcolor(gem_color); wch(4); break;
            case 10: scr_textcolor(2); wch(9); break;
            case 11: scr_textcolor(13); wch(24); break;
            case 12: scr_textcolor(12); wch(140); break;
            case 13: scr_textbackground(5); scr_textcolor(3); wch(236); bak(0); break;
            case 14: scr_textcolor(6); wch(219); break;
            case 15: scr_textcolor(11); wch(233); break;
            case 16: scr_textcolor(7); wch(249); break;
            case 17: scr_textcolor(25); bak(1); wch(176); bak(0); break;
            case 18: scr_textcolor(c1); bak(4); wch(2); bak(0); break;
            case 19: scr_textcolor(6); bak(2); wch(176); bak(0); break;
            case 20: scr_textcolor(6); bak(2); wch(177); bak(0); break;
            case 21: scr_textcolor(15); wch(157); break;
#if GAME_DUNGEONS
            case 22: scr_textcolor(12); bak(4); wch(178); bak(0); break;
            case 24: col(15); bak(1); wch(231); bak(0); break;
            case 25: col(15); wch(239); break;
            case 26: col(11); wch(159); break;
            case 27: col(art_color); wch('*'); break;
            case 28: case 29: case 30: case 31: case 32: break;
            case 40: bak(7); col(16); wch(240); bak(0); break;
#else
            case 22: scr_textcolor(28); bak(4); wch(178); bak(0); break;
            case 23: scr_textcolor(7); wch(176); break;
            case 24: col(15); scr_textbackground(2); wch(12); bak(0); break;
            case 31: bak(7); col(16); wch(240); bak(0); break;
#endif
            default:
                col(gem_color); bak(6);
                if (gem_color == 6) col(0);
#if GAME_DUNGEONS
                wch(toupper(o));
#else
                wch(o);
#endif
                bak(0);
                break;
            }
        }
    }
}

static void load_level(int lvl)
{
    if (lvl >= 1 && lvl <= LEVEL_COUNT && GAME_LEVEL_ROWS[lvl][0])
        convert_format(lvl);
    else
        create_playfield();
}

/* ------------------------------------------------------------------ */
/* keyboard                                                            */
/* ------------------------------------------------------------------ */

static void bad_key_sound(void)
{
    snd(540); msleep(40);
    for (int x = 1; x <= 4; x++) {
        snd(100); msleep(15); nosound_(); msleep(15);
    }
    nosound_();
}

static int get_key(void)
{
    int key, scan;
    if (!plat_keypressed()) return 0;
    key = plat_readkey();
    if (key == 27) {
        if (plat_keypressed()) {
            int k2 = plat_readkey();
            scan = (k2 >= 0x100) ? (k2 & 0xff) : k2;
            if (scan == 72 || scan == 80 || scan == 77 || scan == 75 ||
                scan == 71 || scan == 79 || scan == 73 || scan == 81)
                return scan + 100;
            bad_key_sound();
            return 0;
        }
        return 81;
    }
    if (key >= 0x100) {
        scan = key & 0xff;
        if (scan == 72 || scan == 80 || scan == 77 || scan == 75 ||
            scan == 71 || scan == 79 || scan == 73 || scan == 81)
            return scan + 100;
        bad_key_sound();
        return 0;
    }
    switch (key) {
    case 119: case 87: return 87;   /* W */
    case 116: case 84: return 84;   /* T */
    case 112: case 80: return 80;   /* P */
    case 113: case 81: return 81;   /* Q */
    case 115: case 83: return 83;   /* S */
    case 114: case 82: return 82;   /* R */
    case 117: case 85: return 171;  /* U */
    case 105: case 73: return 172;  /* I */
    case 111: case 79: return 173;  /* O */
    case 106: case 74: return 175;  /* J */
    case 107: case 75: return 177;  /* K */
    case 110: case 78: return 179;  /* N */
    case 109: case 77: return 180;  /* M */
    case 44: return 181;            /* , */
    default: bad_key_sound(); return 0;
    }
}

/* ------------------------------------------------------------------ */
/* whip hit                                                            */
/* ------------------------------------------------------------------ */

static void hit(int x, int y, int ch)
{
    int thing = pf[x][y];
    for (int i = 1; i <= 30; i++) {
        colran(rnd(16));
        at(x, y);
        wch(ch);
    }
    at(x, y);
    switch (thing) {
    case 1: case 2: case 3:
        pf[x][y] = 0; wch(' '); score += thing;
        snd(400); msleep(20); snd(90);
        break;
    case 4: case 19: case 20: {
        int glyph = (thing == 4) ? 178 : (thing == 19 ? 176 : 177);
        if (rnd(7) < whip_power) {
            wch(' '); pf[x][y] = 0;
            for (int i = 2600; i >= 20; i--) snd(rnd(i));
            snd(90);
        } else {
            snd(130); msleep(25); snd(90);
            scr_textcolor(6);
            if (thing == 19 || thing == 20) bak(2);
            wch(glyph);
            if (thing == 19 || thing == 20) bak(0);
        }
        break;
    }
    case 6:
        scr_textcolor(16); scr_textbackground(7); wch(240); bak(0); break;
    case 10: case 15: case 16: case 18:
        pf[x][y] = 0; wch(' ');
        snd(400); msleep(20); snd(70);
        break;
    case 5: scr_textcolor(15); wch(244); break;
    case 7: scr_textcolor(14); bak(4); wch(15); bak(0); break;
    case 8: scr_textcolor(11); wch(232); break;
    case 9: scr_textcolor(gem_color); wch(4); break;
    case 11: scr_textcolor(13); wch(24); break;
    case 12: scr_textcolor(12); wch(140); break;
    case 13: scr_textcolor(3); scr_textbackground(5); wch(236); bak(0); break;
    case 14: scr_textcolor(6); wch(219); break;
    case 17: scr_textcolor(25); bak(1); wch(176); bak(0); break;
    case 21: scr_textcolor(15); wch(157); break;
#if GAME_DUNGEONS
    case 22: scr_textcolor(12); bak(4); wch(178); bak(0); break;
    case 23: scr_textcolor(7); wch(176); break;
    case 24: col(15); bak(1); wch(231); bak(0); break;
    case 25: col(15); wch(239); break;
    case 26: col(11); wch(159); break;
    case 27: col(art_color); wch('*'); break;
    case 28: case 29: case 30: case 31: col(7); wch(' '); break;
    case 32: pf[x][y] = 0; wch(' '); break;
#else
    case 22: scr_textcolor(28); bak(4); wch(178); bak(0); break;
    case 23: scr_textcolor(7); wch(176); break;
    case 24: col(15); bak(5); wch(12); bak(0); break;
#endif
    default: pf[x][y] = 0; wch(' '); break;
    }
}

/* ------------------------------------------------------------------ */
/* player movement                                                     */
/* ------------------------------------------------------------------ */

static void drain_go_key(void)
{
    if (plat_keypressed()) {
        int c = plat_readkey();
        if (c == 27) (void)plat_readkey();
    }
}

static void go_step(int xway, int yway)
{
    pf[px][py] = 0;
    at(px, py);
    wch(' ');
    px += xway;
    py += yway;
    pf[px][py] = PLAYER;
    if (tm[5] < 1) {
        at(px, py); scr_textcolor(14); bak(4);
        wch(CH_PLAYER);
        scr_textbackground(0);
    } else {
        at(px, py); wch(' ');
    }
    footstep();
    drain_go_key();
}

static void write_gem_counter(void)
{
    char b[32];
    if (gems > 9) scr_textcolor(4); else scr_textcolor(20);
    bak(7);
    at(71, 8);
    w("     ");
    snprintf(b, sizeof(b), "%d", gems);
    at(73 - (int)strlen(b) / 2, 8);
    w(b);
    scr_textbackground(0);
}

static int in_bomb_set(int v)
{
#if GAME_DUNGEONS
    return v == 0 || (v >= 1 && v <= 4) || v == 13 || v == 16 || v == 19 ||
           (v >= 28 && v <= 32);
#else
    return v == 0 || (v >= 1 && v <= 4) || v == 13 || v == 16 || v == 19;
#endif
}

static void move_player(int xway, int yway)
{
    int nx = px + xway, ny = py + yway;
    if (nx < XBOT || nx > XTOP || ny < YBOT || ny > YTOP) {
        static_sound();
        add_score(20);
        ck();
        if (!has_found(0)) {
            set_found(0);
            flash(16, 25, "An electrified Wall blocks your way.");
        }
        return;
    }
    int thing = pf[nx][ny];
    switch (thing) {
    case 0:
        go_step(xway, yway);
        break;
    case 1: case 2: case 3:
#if GAME_DUNGEONS
        gems -= thing;
        if (gems < 0) dead();
        add_score(thing);
        snd(200 + 200 * thing); msleep(25); nosound_();
        go_step(xway, yway);
        if (plat_keypressed()) {
            int c = plat_readkey();
            if (c == 27) (void)plat_readkey();
        }
#else
        go_step(xway, yway);
        gems -= thing;
        if (gems < 0) dead();
        add_score(thing);
        snd(thing == 1 ? 600 : 800); msleep(25); nosound_();
#endif
        break;
    case 4:
        block_sound();
        add_score(4);
        ck();
        if (!has_found(4)) {
            set_found(4);
            flash(18, 25, "A crumbled Wall blocks your way.");
        }
        break;
    case 5:
        go_step(xway, yway);
        grab_sound();
        whips++;
        add_score(5);
        if (!has_found(5)) {
            set_found(5);
            flash(26, 25, "You found a Whip.");
        }
        break;
    case 6: { /* stairs */
        go_step(xway, yway);
#if GAME_DUNGEONS
        ck();
#endif
        if (level == BOTTOM) {
            footstep(); msleep(300);
            footstep(); msleep(300);
            footstep();
            col(14);
            for (int x = 1; x <= 175; x++) {
                snd(rnd(3000) + x);
                at(px, py);
                bak(rnd(8));
                col(14);
                wch(CH_PLAYER);
                colran(rnd(16));
                bak(0);
                print_at(15, 25, "Oh no, something strange is happening!");
            }
            for (int i = 1200; i >= 20; i--) snd(rnd(i));
            col(14); bak(4);
            for (int x = 1; x <= 650; x++) {
                snd(x * 25);
                at(px, py);
                wch(220 + rnd(4));
            }
            nosound_();
            at(px, py);
            col(16);
            bak(2);
            wch(CH_STAIRS);
            restore_border();
#if GAME_DUNGEONS
            flash(6, 25, "You are magically transported from the Dungeons of Kroz!");
#else
            flash(6, 25, "You are magically transported from the Caverns of Kroz!!");
#endif
            won();
        }
        if (mix_up) level = rnd(MIXUP_RANGE) + 2;
        else level++;
        add_score(6);
        if (!has_found(6)) {
            set_found(6);
            flash(14, 25, "Stairs take you to the next lower level.");
#if GAME_DUNGEONS
            ck();
#endif
        }
        footstep();
        load_level(level);
        footstep();
        if (c1 == 9) {
            bak(gem_color);
#if GAME_DUNGEONS
            scr_window(2, 2, 65, 24);
            scr_clrscr();
            bak(0);
            scr_window(2, 2, 65, 24);
            scr_clrscr();
            scr_window(1, 1, 80, 25);
#else
            for (int x = 1; x <= 30; x++) {
                scr_window(32 - x, 12 - (x / 3), 35 + x, 14 + (x / 3));
                scr_clrscr();
            }
            bak(0);
            for (int x = 1; x <= 30; x++) {
                scr_window(32 - x, 12 - (x / 3), 35 + x, 14 + (x / 3));
                scr_clrscr();
            }
            scr_window(1, 1, 80, 25);
#endif
        } else {
            scr_window(2, 2, 65, 24);
            at(1, 22);
            for (int i = 1; i <= 24; i++) scr_newline();
        }
        scr_window(1, 1, 80, 25);
        border();
        tm[1] = 5; tm[2] = 6; tm[3] = 7;
        tm[4] = 0; tm[5] = 0; tm[6] = 0;
        footstep();
        display_playfield();
        footstep();
        for (int x = 1; x <= 600; x++) {
            at(px, py); colran(rnd(16)); bak(rnd(8));
            wch(CH_PLAYER); snd(x / 2);
        }
        at(px, py); col(14); bak(4); wch(CH_PLAYER); bak(0);
#if GAME_DUNGEONS
        nosound_();
#else
        ck();
        nosound_();
#endif
        i_score = score; i_gems = gems; i_whips = whips;
        i_teleports = teleports; i_keys = keys; i_whip_power = whip_power;
        i_difficulty = difficulty; i_px = px; i_py = py;
        i_found_set = found_set;
#if GAME_DUNGEONS
        if (level == 30)
            flash(11, 25, "You notice something unusual about this dungeon!");
#else
        if (level == 31)
            flash(9, 25, "You see a wonderful vision floating above the lava!");
        if (level == 40)
            flash(16, 25, "You have found the Temple of Kroz!");
#endif
        break;
    }
    case 7: { /* chest */
        go_step(xway, yway);
#if GAME_DUNGEONS
        for (int xb = 3; xb <= 42; xb++)
            for (int yb = 3; yb <= 42; yb++) { snd(xb * yb); msleep(1); }
        nosound_();
        int add_w = rnd(2) + 2;
        int add_g = rnd(difficulty) + 2;
        whips += add_w;
        gems += add_g;
        add_score(7);
        bak(0);
        ck();
        do {
            char b[128];
            colran(rnd(16));
            at(10, 25);
            snprintf(b, sizeof(b), "You found %d gems and %d whips inside the chest!", add_g, add_w);
            w(b);
        } while (!plat_keypressed());
        restore_border();
#else
        for (int xb = 1; xb <= 45; xb++)
            for (int yb = 1; yb <= 45; yb++) { snd(xb * yb); msleep(1); }
        nosound_();
        int add_w = rnd(3) + 2;
        int add_t = 2;
        int add_g = rnd(difficulty) + 2;
        whips += add_w;
        teleports += add_t;
        gems += add_g;
        add_score(7);
        bak(0);
        ck();
        do {
            char b[128];
            colran(rnd(16));
            at(10, 25);
            snprintf(b, sizeof(b), "You found %d whips, %d teleport spells and %d gems!", add_w, add_t, add_g);
            w(b);
        } while (!plat_keypressed());
        restore_border();
#endif
        break;
    }
    case 8:
        go_step(xway, yway);
#if GAME_DUNGEONS
        add_score(5);
#else
        add_score(8);
#endif
        for (int x = 7; x >= 1; x--) { snd(x * 50 + 300); msleep(x * 10 + 40); }
        nosound_();
        tm[4] = fast_pc ? 180 : 60;
        tm[6] = 0;
        if (!has_found(8)) {
            set_found(8);
            flash(18, 25, "You activated a Slow Time spell.");
        }
        break;
    case 9:
        go_step(xway, yway);
        grab_sound();
        gems++;
        add_score(9);
        if (!has_found(9)) {
            set_found(9);
            flash(15, 25, "Gems give you both points and strength.");
        }
        break;
    case 10:
        go_step(xway, yway);
        add_score(10);
        for (int x = 1; x <= 4; x++) { snd(600); msleep(50); nosound_(); msleep(50); }
        nosound_();
        at(px, py); wch(' ');
        tm[5] = fast_pc ? 120 : (GAME_DUNGEONS ? 35 : 50);
        if (!has_found(10)) {
            set_found(10);
            flash(13, 25, "You found an Invisibility ring--big points!");
        }
        break;
    case 11:
        go_step(xway, yway);
        grab_sound();
        teleports++;
        add_score(11);
        if (!has_found(11)) {
            set_found(11);
            flash(20, 25, "You found a Teleport scroll.");
        }
        break;
    case 12:
        go_step(xway, yway);
        keys++;
        grab_sound();
        update_info();
        if (!has_found(12)) {
            set_found(12);
            flash(22, 25, "Use Keys to unlock doors.");
        }
        break;
    case 13:
        if (keys < 1) {
            for (int x = 1; x <= 15; x++) { snd(rnd(99) + 30); msleep(15); nosound_(); msleep(15); }
            ck();
            if (!has_found(13)) {
                set_found(13);
                flash(18, 25, "To pass the Door you need a Key.");
            }
        } else {
            keys--;
#if GAME_DUNGEONS
            add_score(11);
#else
            add_score(13);
#endif
            for (int x = 10; x <= 90; x++) { snd(x); msleep(15); }
            ck();
            go_step(xway, yway);
#if GAME_DUNGEONS
            if (level == 30 && px == 53 && py == 13)
                flash(17, 25, "You have found the magical Staff!");
#endif
        }
        break;
    case 14: case 17:
        if (thing == 14) block_sound();
        else { for (int x = 1; x <= 500; x++) snd(rnd(x * 2 + 200) + x); nosound_(); }
        add_score(14);
        ck();
        if (!has_found(thing)) {
            set_found(thing);
            if (thing == 14) flash(20, 25, "A solid Wall blocks your way.");
            else flash(18, 25, "You cannot travel through Water.");
        }
        break;
    case 15:
        go_step(xway, yway);
        add_score(15);
        for (int x = 1; x <= 7; x++) { snd(x * 50 + 300); msleep(x * 10 + 40); }
        nosound_();
        tm[6] = fast_pc ? 140 : 50;
        tm[4] = 0;
        if (!has_found(15)) {
            set_found(15);
            flash(18, 25, "You activated a Speed Time spell.");
        }
        break;
    case 16: {
        go_step(xway, yway);
        add_score(16);
        if (!has_found(16)) {
            set_found(16);
            flash(19, 25, "You activated a Teleport trap!");
        }
        for (int x = 1; x <= 100; x++) {
            at(px, py); colran(rnd(16)); bak(rnd(8)); wch(CH_PLAYER);
        }
        at(px, py); bak(0); colran(0); wch(' ');
        for (int yb = 30; yb >= 1; yb--)
            for (int xb = 350; xb >= 20; xb--) snd(yb * xb);
        nosound_();
        pf[px][py] = 0;
        px = 0;
        do {
            int x = rnd(XSIZE) + XBOT;
            int y = rnd(YSIZE) + YBOT;
            if (pf[x][y] == 0) { px = x; py = y; pf[px][py] = PLAYER; }
        } while (px == 0);
        for (int xb = 1; xb <= 500; xb++) {
            at(px, py); colran(rnd(16)); bak(rnd(8)); wch(CH_PLAYER);
        }
        if (tm[5] < 1) {
            at(px, py); col(14); bak(4); wch(CH_PLAYER); bak(0);
        } else {
            at(px, py); bak(0); wch(' ');
        }
        ck();
        break;
    }
    case 18:
        go_step(xway, yway);
        whip_power++;
        add_score(GAME_DUNGEONS ? 15 : 18);
        for (int x = 3; x <= 35; x++)
            for (int y = 45; y <= 52; y++) {
                snd(x * y); msleep(7); nosound_(); msleep(15);
                colran(rnd(8));
                at(px, py); wch(CH_PLAYER);
            }
        bak(4); col(14);
        at(px, py); wch(CH_PLAYER);
        bak(0);
        flash(24, 25, "Increased whip power!");
        break;
    case 19: case 20:
        block_sound();
        add_score(4);
        ck();
        if (!has_found(thing)) {
            set_found(thing);
            if (thing == 19) flash(14, 25, "You cannot travel through forest terrain.");
            else flash(24, 25, "A tree blocks your way.");
        }
        break;
    case 21: { /* magic bomb */
        go_step(xway, yway);
        if (!has_found(21)) {
            set_found(21);
            flash(20, 25, "You activated a Magic Bomb!");
        }
        int xr = 0, xl = 0, yr = 0, yl = 0;
        for (int i = 70; i <= 600; i++) { snd(i * 2); msleep(3); }
        bor(4);
        for (int i = 5000; i >= 20; i--) snd(rnd(i));
        for (int width = 1; width <= 4; width++) {
            snd(30);
            if (px - width > 1) xl = width;
            if (px + width < 66) xr = width;
            if (py - width > 1) yl = width;
            if (py + width < 25) yr = width;
            for (int x = px - xl; x <= px + xr; x++)
                for (int y = py - yl; y <= py + yr; y++)
                    if (in_bomb_set(pf[x][y])) {
                        at(x, y); scr_textcolor(12); wch(CH_WALL);
                    }
        }
        for (int width = 1; width <= 4; width++) {
            if (px - width > 1) xl = width;
            if (px + width < 66) xr = width;
            if (py - width > 1) yl = width;
            if (py + width < 25) yr = width;
            for (int x = px - xl; x <= px + xr; x++)
                for (int y = py - yl; y <= py + yr; y++)
                    if (in_bomb_set(pf[x][y])) {
                        at(x, y); scr_textcolor(0); wch(' ');
#if GAME_DUNGEONS
                        if (pf[x][y] >= 1 && pf[x][y] <= 3) score += pf[x][y];
#else
                        if (pf[x][y] >= 1 && pf[x][y] <= 3) score += 1;
#endif
                        pf[x][y] = 0;
                    }
        }
        nosound_();
        bor(1);
        update_info();
        ck();
        break;
    }
    case 22:
        go_step(xway, yway);
        gems -= 10;
        for (int x = 400; x >= 20; x--)
            for (int y = 7; y >= 2; y--) snd(rnd(y * x + 100) + y * x);
        nosound_();
        if (gems < 0) {
            gems = 0;
            add_score(22);
            dead();
        } else {
            add_score(22);
        }
        ck();
        if (!has_found(22)) {
            set_found(22);
            flash(22, 25, "Lava causes heavy damage!");
        }
#if !GAME_DUNGEONS
        if (level == 40 && px >= 32 && px <= 34 && py == 12)
            flash(16, 25, "Before you lies the Amulet of Wealth.");
#endif
        break;
    case 23:
        go_step(xway, yway);
        for (int x = 300; x >= 30; x--) {
            scr_textcolor(x % 16);
            print_at(22, 25, "Oh no, a Bottomless Pit!");
            snd(x * 8);
            at(px, py); scr_textcolor(14);
            if (x > 250) wch(CH_PLAYER);
            else if (x > 200) wch(9);
            else if (x > 150) wch(111);
            else if (x > 100) wch(248);
            else if (x > 50) wch(249);
            else if (x > 0) wch(250);
        }
        for (int i = 1000; i >= 20; i--) snd(rnd(i));
        nosound_();
        dead();
        break;
    case 24: /* Amulet (Caverns) / Staff (Dungeons) */
#if GAME_DUNGEONS
        if (level == BOTTOM) {
            for (int x = 1; x <= 24; x++)
                for (int y = 5; y >= 1; y--) {
                    snd(x * 45 + y * 10); msleep(y * 3); nosound_(); msleep(40);
                    at(51, 13); colran(rnd(16)); wch(231);
                }
            at(51, 13); col(16); bak(4); wch(CH_STAIRS); bak(0);
            pf[nx][ny] = 6;
            score += 2500;
            update_info();
            flash(21, 25, "The Staff is finally yours!");
        }
#else
        if (level == BOTTOM) { /* player won the game! */
            for (int x = 1; x <= 24; x++)
                for (int y = 5; y >= 1; y--) {
                    snd(x * 45 + y * 10); msleep(y * 3); nosound_(); msleep(40);
                    at(33, 13); colran(rnd(16)); wch(12);
                }
            at(33, 13); col(16); bak(2); wch(CH_STAIRS); bak(0);
            pf[nx][ny] = 6;
            score += 2500;
            update_info();
            flash(15, 25, "The priceless Amulet is finally yours!");
        } else { /* player grabbed an illusion */
            for (int x = 24; x >= 1; x--)
                for (int y = 1; y <= 5; y++) {
                    snd(x * 45 + y * 10); msleep(y * 3); nosound_(); msleep(40);
                    at(50, 24); colran(rnd(16)); wch(12);
                }
            at(50, 24); wch(' ');
            pf[nx][ny] = 0;
            flash(12, 25, "The beautiful vision fades before your eyes!");
        }
#endif
        break;
#if GAME_DUNGEONS
    case 25: { /* tunnel */
        px_old = px; py_old = py;
        go_step(xway, yway);
        msleep(350); footstep(); msleep(500); footstep();
        pf[px][py] = 25;
        at(px, py); col(15); wch(239);
        if (!has_found(25)) {
            set_found(25);
            flash(17, 25, "You have entered a secret Tunnel!");
        }
        int tx, ty;
        do {
            snd(rnd(3000) + 100);
            tx = rnd(XSIZE) + XBOT;
            ty = rnd(YSIZE) + YBOT;
        } while (!(pf[tx][ty] == 25 && (px_old + xway != tx || py_old + yway != ty)));
        int done = 0;
        for (int i = 1; i <= 100; i++) {
            snd(rnd(3000) + 100);
            int a = rnd(3) - 1;
            int b = rnd(3) - 1;
            int xx = tx + a, yy = ty + b;
            if (xx >= 0 && xx < 70 && yy >= 0 && yy < 30 && pf[xx][yy] == 0 && !done) {
                if (!(xx < XBOT || xx > XTOP || yy < YBOT || yy > YTOP)) {
                    done = 1;
                    tx = xx; ty = yy;
                }
            }
        }
        nosound_();
        if (!done) { tx = px_old; ty = py_old; }
        px = tx; py = ty;
        pf[px][py] = PLAYER;
        for (int x = 1; x <= 400; x++) {
            snd(rnd(1000));
            at(px, py); colran(rnd(16)); bak(rnd(8)); wch(CH_PLAYER);
        }
        nosound_();
        if (tm[5] < 1) {
            at(px, py); scr_textcolor(14); bak(4); wch(CH_PLAYER); scr_textbackground(0);
        } else {
            at(px, py); bak(0); col(0); wch(' ');
        }
        ck();
        break;
    }
    case 26: /* freeze */
        go_step(xway, yway);
        add_score(11);
        grab_sound();
        for (int x = 1; x <= 5000; x++) snd(rnd(1000) + x + 200);
        nosound_();
        tm[7] = 25;
        if (!has_found(26)) {
            set_found(26);
            flash(15, 25, "You have activated a Freeze Time spell!");
        }
        break;
    case 27: /* artifact */
        go_step(xway, yway);
        add_score(10);
        grab_sound();
        if (!has_found(27)) {
            set_found(27);
            flash(17, 25, "You have found an ancient Artifact!");
        }
        break;
    case 28: { /* quake */
        go_step(xway, yway);
        if (!has_found(28)) {
            set_found(28);
            flash(21, 25, "Oh no, an Earthquake trap!");
        }
        for (int i = 1; i <= 2500; i++) snd(rnd(i));
        nosound_();
        for (int i = 1; i <= 50; i++) {
            int done = 0;
            do {
                int x = rnd(XSIZE) + XBOT;
                int y = rnd(YSIZE) + YBOT;
                int v = pf[x][y];
                if (v == 0 || (v >= 1 && v <= 3) || v == 5 || (v >= 7 && v <= 11) ||
                    v == 14 || v == 15 || v == 16 || v == 26 || v == 32) {
                    done = 1;
                    pf[x][y] = 4;
                    at(x, y); col(6); wch(CH_BLOCK);
                }
            } while (rnd(100) != 0 && !done);
            for (int xb = 1; xb <= 400; xb++) snd(rnd(200));
            nosound_();
        }
        for (int i = 2500; i >= 20; i--) snd(rnd(i));
        nosound_();
        break;
    }
    case 29:
        at(nx, ny); col(6); wch(CH_BLOCK);
        pf[nx][ny] = 4;
        block_sound();
        ck();
        if (!has_found(29)) {
            set_found(29);
            flash(13, 25, "An invisible crumbled Wall blocks your way.");
        }
        break;
    case 30:
        at(nx, ny); col(6); wch(219);
        pf[nx][ny] = 14;
        block_sound();
        ck();
        if (!has_found(30)) {
            set_found(30);
            flash(17, 25, "An invisible Wall blocks your way.");
        }
        break;
    case 31:
        at(nx, ny); col(3); bak(5); wch(236); bak(0);
        pf[nx][ny] = 13;
        block_sound();
        ck();
        if (!has_found(31)) {
            set_found(31);
            flash(17, 25, "An invisible Door blocks your way.");
        }
        break;
    case 32:
        go_step(xway, yway);
        break;
#endif
    default:
        break;
    }
}

/* ------------------------------------------------------------------ */
/* monster movement (MONSTER3.INC)                                     */
/* ------------------------------------------------------------------ */

static int monster_blocks(int v)
{
#if GAME_DUNGEONS
    return (v >= 1 && v <= 3) || v == 13 || v == 14 || v == 17 ||
           (v >= 19 && v <= 25) || (v >= 28 && v <= 32);
#else
    return (v >= 1 && v <= 3) || v == 13 || v == 14 || v == 17 ||
           (v >= 19 && v <= 23);
#endif
}

static int monster_color(int kind)
{
    if (kind == 1) return 12;
    if (kind == 2) return 10;
    return c1;
}

static int monster_glyph(int kind)
{
    if (kind == 1) return 142;
    if (kind == 2) return 153;
    return 234;
}

static void move_monsters(int kind)
{
    uint8_t *ax, *ay;
    int count;

    if (kind == 1) {
        if (tm[6] > 0) tm[1] = fast_pc ? 3 : 0;
        else if (tm[4] < 1) tm[1] = stime;
        else tm[1] = stime * 5;
        if (snum < 1) return;
        ax = sx; ay = sy; count = snum;
    } else if (kind == 2) {
        if (tm[6] > 0) tm[2] = fast_pc ? 3 : 0;
        else if (tm[4] < 1) tm[2] = mtime;
        else tm[2] = mtime * 5;
        if (mnum < 1) return;
        ax = mx; ay = my; count = mnum;
    } else {
        if (tm[6] > 0) tm[3] = fast_pc ? 3 : 0;
        else if (tm[4] < 1) tm[3] = ftime;
        else tm[3] = ftime * 5;
        if (fnum < 1) return;
        ax = fx; ay = fy; count = fnum;
    }

    for (int loop = 1; loop <= count; loop++) {
        int skip = 0;
        if (ax[loop] == 0) {
            skip = 1;
        } else if (!(pf[ax[loop]][ay[loop]] >= 1 && pf[ax[loop]][ay[loop]] <= 3)) {
            ax[loop] = 0;
            skip = 1;
        }
        if (!skip) {
            int colr = monster_color(kind);
            int glyph = monster_glyph(kind);
            pf[ax[loop]][ay[loop]] = 0;
            at(ax[loop], ay[loop]);
            wch(' ');
            xdir = 0; ydir = 0;
            if (px < ax[loop]) { ax[loop]--; xdir = 1; }
            else if (px > ax[loop]) { ax[loop]++; xdir = -1; }
            if (py < ay[loop]) { ay[loop]--; ydir = 1; }
            else if (py > ay[loop]) { ay[loop]++; ydir = -1; }
            at(ax[loop], ay[loop]);
            int v = pf[ax[loop]][ay[loop]];
            if (v == 0) {
                scr_textcolor(colr);
                wch(glyph);
                snd(20); nosound_();
                pf[ax[loop]][ay[loop]] = (uint8_t)kind;
            } else if (monster_blocks(v)) {
                ax[loop] = (uint8_t)(ax[loop] + xdir);
                ay[loop] = (uint8_t)(ay[loop] + ydir);
                pf[ax[loop]][ay[loop]] = (uint8_t)kind;
                at(ax[loop], ay[loop]);
                scr_textcolor(colr);
                wch(glyph);
            } else if (v == 4) {
                pf[ax[loop]][ay[loop]] = 0;
                ax[loop] = 0;
                wch(' ');
                score += kind;
                snd(800); msleep(18); snd(400); msleep(20); nosound_();
            } else if (v == 6) {
                ax[loop] = 0;
                for (int x = 1000; x >= 20; x--) snd(x);
                nosound_();
            } else if (v == PLAYER) {
#if GAME_DUNGEONS
                snd(200 + 200 * kind);
#else
                snd(1000 - 200 * kind);
#endif
                msleep(25); nosound_();
                ax[loop] = 0;
                gems -= kind;
                if (gems < 0) dead();
                write_gem_counter();
            } else {
                scr_textcolor(colr);
                wch(glyph);
                pf[ax[loop]][ay[loop]] = (uint8_t)kind;
                grab_sound();
            }
        }
        if (rnd(6 + kind) == 1) player_move();
    }
}

static void move_slow(void) { move_monsters(1); }
static void move_medium(void) { move_monsters(2); }
static void move_fast(void) { move_monsters(3); }

/* ------------------------------------------------------------------ */
/* save / restore                                                      */
/* ------------------------------------------------------------------ */

static int save_dat(void)
{
    SaveData d;
    memset(&d, 0, sizeof(d));
    d.s_level = level;
    d.s_score = i_score;
    d.s_gems = i_gems;
    d.s_whips = i_whips;
    d.s_teleports = i_teleports;
    d.s_keys = i_keys;
    d.s_whip_power = i_whip_power;
    d.s_difficulty = i_difficulty;
    d.s_px = i_px;
    d.s_py = i_py;
    d.s_found_set = i_found_set;
    d.s_mixup = mix_up;
    char path[1024];
    FILE *f = fopen(data_file(DAT_FILENAME, path, sizeof(path)), "wb");
    if (!f) return -1;
    size_t n = fwrite(&d, sizeof(d), 1, f);
    fclose(f);
    return n == 1 ? 0 : -1;
}

static int load_dat(SaveData *d)
{
    char path[1024];
    FILE *f = fopen(data_file(DAT_FILENAME, path, sizeof(path)), "rb");
    if (!f) return -1;
    size_t n = fread(d, sizeof(*d), 1, f);
    fclose(f);
    return n == 1 ? 0 : -1;
}

/* ------------------------------------------------------------------ */
/* Player_Move                                                         */
/* ------------------------------------------------------------------ */

static void player_move(void)
{
    int key = get_key();
    switch (key) {
    case 0:
        break;
    case 80: { /* Pause */
        scr_textbackground(0);
        play_tone(500, 500, 100);
        play_tone(200, 100, 2);
        do {
            colran(rnd(16));
            print_at(19, 25, "Press any key to resume game.");
        } while (!plat_keypressed());
        restore_border();
        break;
    }
    case 81: { /* Quit */
        play_tone(600, 600, 100);
        play_tone(450, 450, 100);
        play_tone(300, 300, 100);
        play_tone(99, 99, 99);
        do {
            colran(rnd(16));
            print_at(24, 25, "Are you sure (Y/N)?");
        } while (!plat_keypressed());
        int c = plat_readkey();
        if (toupper((unsigned char)c) == 'Y') {
            farewell(0);
        } else {
            restore_border();
        }
        break;
    }
    case 82: { /* Restore */
#if GAME_DUNGEONS
        flash(15, 25, "Are you sure you want to RESTORE (Y/N)?");
        restore_border();
        int c = plat_readkey();
        if (toupper((unsigned char)c) == 'N') break;
#endif
        bak(0); col(15);
#if GAME_DUNGEONS
        ck();
#endif
        print_at(26, 25, "  Restoring...  ");
        SaveData d;
        if (load_dat(&d) != 0) {
            restore_border();
            do {
                colran(rnd(16));
                print_at(14, 25, "A SAVE FILE does not exist on this disk.");
            } while (!plat_keypressed());
            restore_border();
        } else {
            level = d.s_level;
            score = d.s_score;
            gems = d.s_gems;
            whips = d.s_whips;
            teleports = d.s_teleports;
            keys = d.s_keys;
            whip_power = d.s_whip_power;
            difficulty = d.s_difficulty;
            px = d.s_px;
            py = d.s_py;
            found_set = d.s_found_set;
            mix_up = d.s_mixup;
            i_score = score; i_gems = gems; i_whips = whips;
            i_teleports = teleports; i_keys = keys; i_whip_power = whip_power;
            i_difficulty = difficulty; i_px = px; i_py = py;
            i_found_set = found_set;
            update_info();
            msleep(1000);
            load_level(level);
            scr_window(2, 2, 65, 24);
            scr_textbackground(0);
            scr_clrscr();
            scr_window(1, 1, 80, 25);
            border();
            tm[1] = 5; tm[2] = 6; tm[3] = 7;
            tm[4] = 0; tm[5] = 0; tm[6] = 0;
            display_playfield();
            for (int x = 1; x <= 600; x++) {
                at(px, py); colran(rnd(16)); bak(rnd(8));
                wch(CH_PLAYER); snd(x / 2);
            }
#if GAME_DUNGEONS
            nosound_();
            at(px, py); col(14); bak(4); wch(CH_PLAYER); bak(0);
#else
            ck();
            nosound_();
            at(px, py); col(14); bak(4); wch(CH_PLAYER); bak(0);
#endif
        }
#if !GAME_DUNGEONS
        if (level == 31)
            flash(9, 25, "You see a wonderful vision floating above the lava!");
        if (level == 40)
            flash(16, 25, "You have found the Temple of Kroz!");
#endif
        break;
    }
    case 83: { /* Save */
#if GAME_DUNGEONS
        flash(16, 25, "Are you sure you want to SAVE (Y/N)?");
        restore_border();
        int c = plat_readkey();
        if (toupper((unsigned char)c) == 'N') break;
#endif
        bak(0); col(15);
        print_at(28, 25, "  Saving...  ");
        save_dat();
        msleep(1000);
        restore_border();
        break;
    }
    case 84: { /* Teleport */
        if (teleports < 1) { none_sound(); break; }
        teleports--;
        update_info();
        for (int x = 1; x <= 100; x++) {
            at(px, py); colran(rnd(16)); bak(rnd(8)); wch(CH_PLAYER);
        }
        at(px, py); bak(0); colran(0); wch(' ');
#if GAME_DUNGEONS
        {
            int xb = 0;
            do {
                xb += 2;
                int yb = 0;
                do { yb++; snd(xb * yb); } while (yb <= 200);
            } while (xb <= 70);
        }
#else
        ck();
        for (int yb = 30; yb >= 1; yb--)
            for (int xb = 350; xb >= 20; xb--) snd(yb * xb);
#endif
        nosound_();
        pf[px][py] = 0;
        px = 0;
        do {
            int x = rnd(XSIZE) + XBOT;
            int y = rnd(YSIZE) + YBOT;
            if (pf[x][y] == 0) { px = x; py = y; pf[px][py] = PLAYER; }
        } while (px == 0);
        ck();
        for (int xb = 1; xb <= 500; xb++) {
            at(px, py); colran(rnd(16)); bak(rnd(8)); wch(CH_PLAYER);
        }
        if (tm[5] < 1) {
            at(px, py); col(14); bak(4); wch(CH_PLAYER); bak(0);
        } else {
            at(px, py); bak(0); col(0); wch(' ');
        }
        break;
    }
    case 87: { /* Whip */
        if (whips < 1) { none_sound(); break; }
        whips--;
        snd(70);
        if (py > YBOT && px > XBOT) hit(px - 1, py - 1, '\\');
        if (px > XBOT) hit(px - 1, py, 196);
        if (py < YTOP && px > XBOT) hit(px - 1, py + 1, '/');
        if (py < YTOP) hit(px, py + 1, 179);
        if (py < YTOP && px < XTOP) hit(px + 1, py + 1, '\\');
        if (px < XTOP) hit(px + 1, py, 196);
        if (py > YBOT && px < XTOP) hit(px + 1, py - 1, '/');
        if (py > YBOT) hit(px, py - 1, 179);
        nosound_();
        update_info();
        break;
    }
    case 172: move_player(0, -1); break;  /* North */
    case 180: move_player(0, 1); break;   /* South */
    case 177: move_player(1, 0); break;   /* East */
    case 175: move_player(-1, 0); break;  /* West */
    case 171: move_player(-1, -1); break; /* NW */
    case 173: move_player(1, -1); break;  /* NE */
    case 179: move_player(-1, 1); break;  /* SW */
    case 181: move_player(1, 1); break;   /* SE */
    default: break;
    }
}

/* ------------------------------------------------------------------ */
/* main loop                                                           */
/* ------------------------------------------------------------------ */

void game_run(void)
{
    int x;
    scr_reset();
    c1 = 0;
    fast_pc = 0;
    mix_up = 0;
    restart = 0;
    screen_setup();

new_game:
    title();
    border();
    init_screen();
    update_info();
#if GAME_DUNGEONS
    convert_format(1);
#else
    create_playfield();
#endif
    display_playfield();
    i_score = score; i_gems = gems; i_whips = whips;
    i_teleports = teleports; i_keys = keys; i_whip_power = whip_power;
    i_difficulty = difficulty; i_px = px; i_py = py;
    i_found_set = found_set;
    for (x = 1; x <= 800; x++) {
        at(px, py); colran(rnd(16)); bak(rnd(8));
        wch(CH_PLAYER); snd(x / 2);
    }
    at(px, py); col(14); bak(4); wch(CH_PLAYER); nosound_(); bak(0);
    ck();

    do {
        player_move();
        if (plat_keypressed()) skip_time = 801;
        else skip_time++;
        if (skip_time > 800) {
            for (x = 1; x <= TMAX; x++) tm[x]--;
            skip_time = fast_pc ? -150 : 0;
#if GAME_DUNGEONS
            if (tm[7] < 1) {
#endif
                if (tm[1] < 1) move_slow();
                if (tm[2] < 1) move_medium();
                if (tm[3] < 1) move_fast();
#if GAME_DUNGEONS
            }
#endif
            scr_textcolor(4); bak(7);
            at(70, 2);
            char b[32];
            snprintf(b, sizeof(b), "%d", score);
            if (score > 0) strcat(b, "0");
            at(73 - (int)strlen(b) / 2, 2);
            w(b);
            if (tm[5] < 1) {
                bak(4); scr_textcolor(14);
                at(px, py);
                wch(CH_PLAYER);
            }
            scr_textbackground(0);
        }
        plat_present();
    } while (!restart);
    goto new_game;
}
