/* 80x25 CP437 text screen with Turbo Pascal CRT-style text output. */
#include "screen.h"

#include <string.h>

Screen g_screen;

static Cell blank_cell(void) {
    Cell c;
    c.ch = ' ';
    c.fg = g_screen.fg;
    c.bg = g_screen.bg;
    return c;
}

static void fill_cell(int x, int y) {
    if (x < 0 || x >= 80 || y < 0 || y >= 25) return;
    g_screen.cells[y][x] = blank_cell();
}

static void scroll_up(void) {
    int x, y;
    for (y = g_screen.wy1; y < g_screen.wy2; y++)
        for (x = g_screen.wx1; x <= g_screen.wx2; x++)
            g_screen.cells[y][x] = g_screen.cells[y + 1][x];
    for (x = g_screen.wx1; x <= g_screen.wx2; x++)
        fill_cell(x, g_screen.wy2);
}

void scr_reset(void) {
    int x, y;
    memset(&g_screen, 0, sizeof(g_screen));
    g_screen.fg = 7;
    g_screen.bg = 0;
    g_screen.wx1 = 0;
    g_screen.wy1 = 0;
    g_screen.wx2 = 79;
    g_screen.wy2 = 24;
    for (y = 0; y < 25; y++)
        for (x = 0; x < 80; x++) {
            g_screen.cells[y][x].ch = ' ';
            g_screen.cells[y][x].fg = 7;
            g_screen.cells[y][x].bg = 0;
        }
}

void scr_gotoxy(int x, int y) {
    g_screen.cx = x - 1;
    g_screen.cy = y - 1;
    if (g_screen.cx < 0) g_screen.cx = 0;
    if (g_screen.cx > 79) g_screen.cx = 79;
    if (g_screen.cy < 0) g_screen.cy = 0;
    if (g_screen.cy > 24) g_screen.cy = 24;
}

void scr_textcolor(int c) { g_screen.fg = (uint8_t)(c & 15); }
void scr_textbackground(int c) { g_screen.bg = (uint8_t)(c & 7); }

void scr_window(int x1, int y1, int x2, int y2) {
    if (x1 < 1) x1 = 1;
    if (y1 < 1) y1 = 1;
    if (x2 > 80) x2 = 80;
    if (y2 > 25) y2 = 25;
    if (x2 < x1) x2 = x1;
    if (y2 < y1) y2 = y1;
    g_screen.wx1 = x1 - 1;
    g_screen.wy1 = y1 - 1;
    g_screen.wx2 = x2 - 1;
    g_screen.wy2 = y2 - 1;
}

void scr_clrscr(void) {
    int x, y;
    for (y = g_screen.wy1; y <= g_screen.wy2; y++)
        for (x = g_screen.wx1; x <= g_screen.wx2; x++)
            fill_cell(x, y);
    g_screen.cx = g_screen.wx1;
    g_screen.cy = g_screen.wy1;
}

void scr_clreol(void) {
    int x;
    int y = g_screen.cy;
    if (y < g_screen.wy1 || y > g_screen.wy2) return;
    for (x = g_screen.cx; x <= g_screen.wx2; x++)
        if (x >= g_screen.wx1) fill_cell(x, y);
}

void scr_insline(void) {
    int x, y;
    int y0 = g_screen.cy;
    if (y0 < g_screen.wy1 || y0 > g_screen.wy2) return;
    for (y = g_screen.wy2; y > y0; y--)
        for (x = g_screen.wx1; x <= g_screen.wx2; x++)
            g_screen.cells[y][x] = g_screen.cells[y - 1][x];
    for (x = g_screen.wx1; x <= g_screen.wx2; x++)
        fill_cell(x, y0);
}

int scr_wherey(void) { return g_screen.cy + 1; }

static void advance_col(void) {
    g_screen.cx++;
    if (g_screen.cx > g_screen.wx2) {
        g_screen.cx = g_screen.wx1;
        g_screen.cy++;
        if (g_screen.cy > g_screen.wy2) {
            scroll_up();
            g_screen.cy = g_screen.wy2;
        }
    }
}

void scr_putc(uint8_t ch) {
    int x = g_screen.cx;
    int y = g_screen.cy;
    if (y >= g_screen.wy1 && y <= g_screen.wy2 &&
        x >= g_screen.wx1 && x <= g_screen.wx2) {
        g_screen.cells[y][x].ch = ch;
        g_screen.cells[y][x].fg = g_screen.fg;
        g_screen.cells[y][x].bg = g_screen.bg;
    }
    advance_col();
}

void scr_newline(void) {
    g_screen.cx = g_screen.wx1;
    g_screen.cy++;
    if (g_screen.cy > g_screen.wy2) {
        scroll_up();
        g_screen.cy = g_screen.wy2;
    }
}

void scr_puts(const char *s) {
    while (*s) {
        unsigned char ch = (unsigned char)*s++;
        if (ch == '\n') scr_newline();
        else if (ch == '\r') continue;
        else scr_putc(ch);
    }
}

void scr_flatten(char *out, size_t out_size) {
    size_t pos = 0;
    int x, y;
    if (out_size == 0) return;
    for (y = 0; y < 25; y++) {
        for (x = 0; x < 80; x++) {
            if (pos + 1 < out_size) out[pos++] = (char)g_screen.cells[y][x].ch;
        }
        if (pos + 1 < out_size) out[pos++] = '\n';
    }
    out[pos] = '\0';
}
