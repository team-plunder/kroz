/* render.c - rasterise the 80x25 screen with the IBM VGA 8x16 font. */
#include "render.h"
#include "screen.h"
#include "font8x16.h"
#include <stdio.h>
#include <stdlib.h>

const uint32_t vga_palette[16] = {
    0x000000, 0x0000AA, 0x00AA00, 0x00AAAA,
    0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
    0x555555, 0x5555FF, 0x55FF55, 0x55FFFF,
    0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF,
};

int render_width(int scale)
{
    return SCR_COLS * CELL_W * scale;
}

int render_height(int scale)
{
    return SCR_ROWS * CELL_H * scale;
}

void render_rgb(uint8_t *rgb, int scale)
{
    const int w = render_width(scale);
    for (int row = 0; row < SCR_ROWS; row++) {
        for (int col = 0; col < SCR_COLS; col++) {
            const Cell c = g_screen.cells[row][col];
            const uint32_t fg = vga_palette[c.fg & 15];
            const uint32_t bg = vga_palette[c.bg & 7];
            for (int gy = 0; gy < CELL_H; gy++) {
                const uint8_t bits = font8x16[c.ch][gy];
                for (int gx = 0; gx < CELL_W; gx++) {
                    const uint32_t color = (bits & (0x80u >> gx)) ? fg : bg;
                    const int px0 = (col * CELL_W + gx) * scale;
                    const int py = (row * CELL_H + gy) * scale;
                    for (int sy = 0; sy < scale; sy++) {
                        uint8_t *p = rgb + ((size_t)(py + sy) * w + px0) * 3;
                        for (int sx = 0; sx < scale; sx++) {
                            p[0] = (uint8_t)(color >> 16);
                            p[1] = (uint8_t)(color >> 8);
                            p[2] = (uint8_t)(color & 0xFF);
                            p += 3;
                        }
                    }
                }
            }
        }
    }
}

int render_write_ppm(const char *path, int scale)
{
    const int w = render_width(scale), h = render_height(scale);
    uint8_t *rgb = malloc((size_t)w * h * 3);
    if (!rgb) return -1;
    render_rgb(rgb, scale);
    FILE *f = fopen(path, "wb");
    if (!f) {
        free(rgb);
        return -1;
    }
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    fwrite(rgb, 1, (size_t)w * h * 3, f);
    fclose(f);
    free(rgb);
    return 0;
}
