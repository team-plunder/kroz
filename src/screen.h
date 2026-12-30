/* 80x25 CP437 text screen with Turbo Pascal CRT-style text output. */
#ifndef KROZ_SCREEN_H
#define KROZ_SCREEN_H

#include <stdint.h>
#include <stddef.h>

#define SCR_COLS 80
#define SCR_ROWS 25

typedef struct {
    uint8_t ch;   /* CP437 code point */
    uint8_t fg;   /* 0..15 */
    uint8_t bg;   /* 0..7 */
} Cell;

typedef struct {
    Cell cells[25][80];
    int cx, cy;              /* 0-based cursor */
    uint8_t fg, bg;          /* current text colors */
    int wx1, wy1, wx2, wy2;  /* active window, 0-based inclusive */
} Screen;

extern Screen g_screen;

void scr_reset(void);

/* Turbo Pascal CRT style helpers (1-based screen coordinates). */
void scr_gotoxy(int x, int y);
void scr_textcolor(int c);
void scr_textbackground(int c);
void scr_window(int x1, int y1, int x2, int y2);
void scr_clrscr(void);
void scr_clreol(void);
void scr_insline(void);
int  scr_wherey(void);
void scr_putc(uint8_t ch);
void scr_puts(const char *s);
void scr_newline(void);

/* Flatten the visible screen into bytes (rows separated by '\n'). */
void scr_flatten(char *out, size_t out_size);

#endif
