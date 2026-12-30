/* render.h - software renderer: CP437 text screen -> RGB pixels / PPM. */
#ifndef KROZ_RENDER_H
#define KROZ_RENDER_H

#include <stdint.h>

#define CELL_W 8
#define CELL_H 16

int render_width(int scale);
int render_height(int scale);
void render_rgb(uint8_t *rgb, int scale);
int render_write_ppm(const char *path, int scale);

/* VGA 16-colour text palette, 0xRRGGBB */
extern const uint32_t vga_palette[16];

#endif
