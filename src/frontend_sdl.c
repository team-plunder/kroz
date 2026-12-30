/* frontend_sdl.c - SDL2 window, software VGA renderer and square-wave audio. */
#include "platform.h"
#include "screen.h"
#include "render.h"

#include <SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef GAME_TITLE
#define GAME_TITLE "Kingdom of Kroz - Team Plunder"
#endif

#define WIN_W (SCR_COLS * CELL_W * 2)   /* 1280 */
#define WIN_H (SCR_ROWS * CELL_H * 2)   /* 800 */
#define FB_W  (SCR_COLS * CELL_W)       /* 640 */
#define FB_H  (SCR_ROWS * CELL_H)       /* 400 */

static SDL_Window *g_win;
static SDL_Renderer *g_ren;
static SDL_Texture *g_tex;
static uint8_t *g_rgb;
static uint32_t *g_argb;
static int g_ready;
static Uint32 g_last_present;
static unsigned g_rng_state;

#define SQ_SIZE 256
static int g_queue[SQ_SIZE];
static int g_qhead, g_qtail;

static SDL_AudioDeviceID g_adev;
static int g_audio_rate = 44100;
static volatile int g_tone_hz;
static uint32_t g_phase;
static int16_t g_level = 6000;

static uint32_t now_ms(void) { return SDL_GetTicks(); }

static void audio_callback(void *userdata, Uint8 *stream, int len)
{
    int16_t *out = (int16_t *)stream;
    int n = len / (int)sizeof(int16_t);
    int hz = g_tone_hz;
    (void)userdata;
    if (hz <= 0) {
        SDL_memset(stream, 0, (size_t)len);
        return;
    }
    if (hz > 18000) hz = 18000;
    if (hz < 20) hz = 20;
    for (int i = 0; i < n; i++) {
        g_phase += (uint32_t)hz;
        if (g_phase >= (uint32_t)g_audio_rate) {
            g_phase -= (uint32_t)g_audio_rate;
            g_level = (int16_t)-g_level;
        }
        out[i] = g_level;
    }
}

static void present_now(void)
{
    if (!g_ready) return;
    render_rgb(g_rgb, 1);
    const int count = FB_W * FB_H;
    for (int i = 0; i < count; i++) {
        g_argb[i] = 0xFF000000u |
                    ((uint32_t)g_rgb[i * 3] << 16) |
                    ((uint32_t)g_rgb[i * 3 + 1] << 8) |
                    (uint32_t)g_rgb[i * 3 + 2];
    }
    SDL_UpdateTexture(g_tex, NULL, g_argb, FB_W * (int)sizeof(uint32_t));
    SDL_RenderClear(g_ren);
    SDL_RenderCopy(g_ren, g_tex, NULL, NULL);
    SDL_RenderPresent(g_ren);
    g_last_present = now_ms();
}

static void present_throttled(void)
{
    if (!g_ready) return;
    Uint32 n = now_ms();
    if (n - g_last_present >= 16 || n < g_last_present) present_now();
}

static void push_key(int k)
{
    int next = (g_qtail + 1) % SQ_SIZE;
    if (next == g_qhead) return;
    g_queue[g_qtail] = k;
    g_qtail = next;
}

static int pop_key(void)
{
    int k;
    if (g_qhead == g_qtail) return -1;
    k = g_queue[g_qhead];
    g_qhead = (g_qhead + 1) % SQ_SIZE;
    return k;
}

static void sdl_cleanup(void)
{
    if (g_adev) { SDL_CloseAudioDevice(g_adev); g_adev = 0; }
    if (g_tex) { SDL_DestroyTexture(g_tex); g_tex = NULL; }
    if (g_ren) { SDL_DestroyRenderer(g_ren); g_ren = NULL; }
    if (g_win) { SDL_DestroyWindow(g_win); g_win = NULL; }
    if (g_rgb) { free(g_rgb); g_rgb = NULL; }
    if (g_argb) { free(g_argb); g_argb = NULL; }
    if (g_ready) { SDL_Quit(); g_ready = 0; }
}

static void pump_events(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) {
            sdl_cleanup();
            exit(0);
        } else if (e.type == SDL_KEYDOWN) {
            SDL_Keycode k = e.key.keysym.sym;
            int code = 0;
            switch (k) {
            case SDLK_UP: code = K_UP; break;
            case SDLK_DOWN: code = K_DOWN; break;
            case SDLK_LEFT: code = K_LEFT; break;
            case SDLK_RIGHT: code = K_RIGHT; break;
            case SDLK_HOME: code = K_HOME; break;
            case SDLK_END: code = K_END; break;
            case SDLK_PAGEUP: code = K_PGUP; break;
            case SDLK_PAGEDOWN: code = K_PGDN; break;
            case SDLK_RETURN: case SDLK_KP_ENTER: code = '\r'; break;
            case SDLK_BACKSPACE: code = 8; break;
            case SDLK_ESCAPE: code = 27; break;
            case SDLK_TAB: code = '\t'; break;
            default:
                if (k >= 32 && k < 127) code = (int)k;
                break;
            }
            if (code) push_key(code);
        }
    }
}

/* ---- platform API ---- */

void plat_init(void)
{
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "kroz: SDL_Init: %s\n", SDL_GetError());
        exit(1);
    }
    atexit(sdl_cleanup);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    g_win = SDL_CreateWindow(GAME_TITLE,
                             SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                             WIN_W, WIN_H, SDL_WINDOW_RESIZABLE);
    if (!g_win) {
        fprintf(stderr, "kroz: SDL_CreateWindow: %s\n", SDL_GetError());
        exit(1);
    }
    g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_ACCELERATED);
    if (!g_ren) g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_SOFTWARE);
    if (!g_ren) {
        fprintf(stderr, "kroz: SDL_CreateRenderer: %s\n", SDL_GetError());
        exit(1);
    }
    SDL_RenderSetLogicalSize(g_ren, FB_W, FB_H);
    g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                              FB_W, FB_H);
    if (!g_tex) {
        fprintf(stderr, "kroz: SDL_CreateTexture: %s\n", SDL_GetError());
        exit(1);
    }
    SDL_SetTextureScaleMode(g_tex, SDL_ScaleModeNearest);
    g_rgb = (uint8_t *)malloc((size_t)FB_W * FB_H * 3);
    g_argb = (uint32_t *)malloc((size_t)FB_W * FB_H * sizeof(uint32_t));
    if (!g_rgb || !g_argb) {
        fprintf(stderr, "kroz: out of memory\n");
        exit(1);
    }
    g_ready = 1;
    g_rng_state = (unsigned)SDL_GetPerformanceCounter();
    if (g_rng_state == 0) g_rng_state = 0x9e3779b9u;

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) {
        SDL_AudioSpec want, have;
        SDL_zero(want);
        want.freq = 44100;
        want.format = AUDIO_S16SYS;
        want.channels = 1;
        want.samples = 512;
        want.callback = audio_callback;
        g_adev = SDL_OpenAudioDevice(NULL, 0, &want, &have, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
        if (g_adev) {
            g_audio_rate = have.freq;
            SDL_PauseAudioDevice(g_adev, 0);
        }
    }
    present_now();
}

void plat_shutdown(void)
{
    sdl_cleanup();
}

void plat_present(void)
{
    present_throttled();
}

void plat_delay_ms(int ms)
{
    if (ms <= 0) return;
    present_throttled();
    SDL_Delay((Uint32)ms);
}

void plat_sound(int hz)
{
    g_tone_hz = hz;
}

void plat_nosound(void)
{
    g_tone_hz = 0;
}

int plat_keypressed(void)
{
    pump_events();
    present_throttled();
    if (g_qhead != g_qtail) return 1;
    SDL_Delay(1);
    return 0;
}

int plat_readkey(void)
{
    for (;;) {
        pump_events();
        if (g_qhead != g_qtail) return pop_key();
        present_throttled();
        SDL_Delay(1);
    }
}

void plat_drain(void)
{
    g_qhead = g_qtail = 0;
}

uint32_t plat_seed(void)
{
    return (uint32_t)SDL_GetPerformanceCounter();
}

unsigned plat_rng(void)
{
    unsigned x = g_rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng_state = x;
    return x;
}
