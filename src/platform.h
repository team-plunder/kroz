/* platform.h - thin portability layer implemented by each frontend. */
#ifndef KROZ_PLATFORM_H
#define KROZ_PLATFORM_H

#include <stdint.h>

/* Key codes returned by plat_readkey()/plat_keypressed():
 *   0..255        plain ASCII / CP437 byte
 *   0x100|scan    extended key using the IBM PC scan code:
 *                 Up 72, Down 80, Left 75, Right 77, Home 71, End 79,
 *                 PgUp 73, PgDn 81. */
#define KROZ_EXT 0x100
#define K_UP    (KROZ_EXT | 72)
#define K_DOWN  (KROZ_EXT | 80)
#define K_LEFT  (KROZ_EXT | 75)
#define K_RIGHT (KROZ_EXT | 77)
#define K_HOME  (KROZ_EXT | 71)
#define K_END   (KROZ_EXT | 79)
#define K_PGUP  (KROZ_EXT | 73)
#define K_PGDN  (KROZ_EXT | 81)

void plat_init(void);
void plat_shutdown(void);
void plat_present(void);
void plat_delay_ms(int ms);
void plat_sound(int hz);
void plat_nosound(void);
int  plat_keypressed(void);
int  plat_readkey(void); /* blocks until a key is available */
void plat_drain(void);
uint32_t plat_seed(void);
unsigned plat_rng(void);

#endif
