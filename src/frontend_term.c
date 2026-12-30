/* frontend_term.c - ANSI terminal frontend (no external libraries).
 * Requires a UTF-8 terminal at least 80x25.  Maps the VGA 16-colour text
 * screen to ANSI 16-colour SGR and CP437 glyphs to Unicode.
 */
#define _DEFAULT_SOURCE
#define _XOPEN_SOURCE 700
#include "platform.h"
#include "screen.h"
#include "cp437_utf8.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#define TQ_SIZE 256
static int tq[TQ_SIZE];
static int tq_head, tq_tail;
static unsigned char rawbuf[256];
static int raw_len;
static struct termios saved_termios;
static int term_active;
static long long last_present_ms;
static unsigned rng_state;

static const int ansi_fg[16] = {30, 34, 32, 36, 31, 35, 33, 37, 90, 94, 92, 96, 91, 95, 93, 97};
static const int ansi_bg[8] = {40, 44, 42, 46, 41, 45, 43, 47};

static long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}

static void tq_push(int k)
{
    int next = (tq_tail + 1) % TQ_SIZE;
    if (next == tq_head) return;
    tq[tq_tail] = k;
    tq_tail = next;
}

static int tq_pop(void)
{
    int k;
    if (tq_head == tq_tail) return -1;
    k = tq[tq_head];
    tq_head = (tq_head + 1) % TQ_SIZE;
    return k;
}

static void term_cleanup(void)
{
    if (!term_active) return;
    term_active = 0;
    const char seq[] = "\x1b[0m\x1b[?25h\x1b[?1049l";
    ssize_t n = write(STDOUT_FILENO, seq, sizeof(seq) - 1);
    (void)n;
    tcsetattr(STDIN_FILENO, TCSANOW, &saved_termios);
}

static void term_signal(int sig)
{
    const char seq[] = "\x1b[0m\x1b[?25h\x1b[?1049l";
    ssize_t n = write(STDOUT_FILENO, seq, sizeof(seq) - 1);
    (void)n;
    _exit(128 + sig);
}

static void term_read_avail(int timeout_ms)
{
    struct pollfd pfd;
    pfd.fd = STDIN_FILENO;
    pfd.events = POLLIN;
    pfd.revents = 0;
    if (raw_len >= (int)sizeof(rawbuf)) return;
    int pr = poll(&pfd, 1, timeout_ms);
    if (pr > 0 && (pfd.revents & POLLIN)) {
        ssize_t n = read(STDIN_FILENO, rawbuf + raw_len, sizeof(rawbuf) - raw_len);
        if (n > 0) raw_len += (int)n;
    }
}

static void raw_consume(int n)
{
    if (n >= raw_len) { raw_len = 0; return; }
    memmove(rawbuf, rawbuf + n, (size_t)(raw_len - n));
    raw_len -= n;
}

static void term_parse(void)
{
    for (;;) {
        if (raw_len == 0) {
            term_read_avail(0);
            if (raw_len == 0) break;
        }
        unsigned char c = rawbuf[0];
        if (c == 27) {
            if (raw_len == 1) term_read_avail(20);
            if (raw_len == 1) { tq_push(27); raw_consume(1); continue; }
            if (rawbuf[1] == '[') {
                int end = -1;
                for (int i = 2; i < raw_len; i++)
                    if (rawbuf[i] >= 0x40 && rawbuf[i] <= 0x7e) { end = i; break; }
                if (end < 0 && raw_len < (int)sizeof(rawbuf)) {
                    term_read_avail(20);
                    for (int i = 2; i < raw_len; i++)
                        if (rawbuf[i] >= 0x40 && rawbuf[i] <= 0x7e) { end = i; break; }
                }
                if (end < 0) { tq_push(27); raw_consume(1); continue; }
                int key = 0;
                if (end == 2) {
                    switch (rawbuf[2]) {
                    case 'A': key = K_UP; break;
                    case 'B': key = K_DOWN; break;
                    case 'C': key = K_RIGHT; break;
                    case 'D': key = K_LEFT; break;
                    case 'H': key = K_HOME; break;
                    case 'F': key = K_END; break;
                    default: break;
                    }
                } else if (rawbuf[end] == '~' && end >= 3) {
                    int num = 0;
                    for (int i = 2; i < end; i++)
                        if (rawbuf[i] >= '0' && rawbuf[i] <= '9') num = num * 10 + (rawbuf[i] - '0');
                    switch (num) {
                    case 1: case 7: key = K_HOME; break;
                    case 4: case 8: key = K_END; break;
                    case 5: key = K_PGUP; break;
                    case 6: key = K_PGDN; break;
                    default: break;
                    }
                }
                if (key) tq_push(key);
                raw_consume(end + 1);
                continue;
            }
            tq_push(27);
            raw_consume(1);
            continue;
        }
        if (c == '\r' || c == '\n') { tq_push('\r'); raw_consume(1); continue; }
        if (c == 127 || c == 8) { tq_push(8); raw_consume(1); continue; }
        tq_push(c);
        raw_consume(1);
    }
}

static void term_fill(void)
{
    term_read_avail(0);
    if (raw_len > 0) term_parse();
}

static void buf_cat(char *out, size_t cap, size_t *pos, const char *s)
{
    size_t n = strlen(s);
    if (*pos + n >= cap) return;
    memcpy(out + *pos, s, n);
    *pos += n;
}

static void term_draw(void)
{
    char out[131072];
    size_t pos = 0;
    int cur_fg = -1, cur_bg = -1;
    out[0] = 0;
    for (int y = 0; y < SCR_ROWS; y++) {
        char seq[32];
        snprintf(seq, sizeof(seq), "\x1b[%d;1H\x1b[0m", y + 1);
        buf_cat(out, sizeof(out), &pos, seq);
        cur_fg = cur_bg = -1;
        for (int x = 0; x < SCR_COLS; x++) {
            const Cell c = g_screen.cells[y][x];
            if (c.fg != cur_fg || c.bg != cur_bg) {
                snprintf(seq, sizeof(seq), "\x1b[%d;%dm", ansi_fg[c.fg & 15], ansi_bg[c.bg & 7]);
                buf_cat(out, sizeof(out), &pos, seq);
                cur_fg = c.fg;
                cur_bg = c.bg;
            }
            buf_cat(out, sizeof(out), &pos, cp437_utf8[c.ch]);
        }
    }
    buf_cat(out, sizeof(out), &pos, "\x1b[0m");
    size_t off = 0;
    while (off < pos) {
        ssize_t n = write(STDOUT_FILENO, out + off, pos - off);
        if (n < 0) {
            if (errno == EINTR) continue;
            break;
        }
        off += (size_t)n;
    }
    last_present_ms = now_ms();
}

static void term_present_throttled(void)
{
    long long n = now_ms();
    if (n - last_present_ms >= 33) term_draw();
}

/* ---- platform API ---- */

void plat_init(void)
{
    struct termios raw;
    if (tcgetattr(STDIN_FILENO, &saved_termios) == 0) {
        raw = saved_termios;
        cfmakeraw(&raw);
        raw.c_cc[VMIN] = 1;
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    }
    term_active = 1;
    atexit(term_cleanup);
    signal(SIGINT, term_signal);
    signal(SIGTERM, term_signal);
    const char enter[] = "\x1b[?1049h\x1b[?25l\x1b[2J\x1b[H";
    ssize_t n = write(STDOUT_FILENO, enter, sizeof(enter) - 1);
    (void)n;
    last_present_ms = 0;
    term_draw();
}

void plat_shutdown(void)
{
    term_cleanup();
}

void plat_present(void)
{
    term_draw();
}

void plat_delay_ms(int ms)
{
    if (ms <= 0) return;
    term_present_throttled();
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    while (nanosleep(&ts, &ts) == -1 && errno == EINTR) { }
}

void plat_sound(int hz) { (void)hz; }
void plat_nosound(void) {}

int plat_keypressed(void)
{
    term_fill();
    term_present_throttled();
    if (tq_head != tq_tail) return 1;
    usleep(1000);
    return 0;
}

int plat_readkey(void)
{
    for (;;) {
        term_fill();
        if (tq_head != tq_tail) return tq_pop();
        term_present_throttled();
        usleep(1000);
    }
}

void plat_drain(void)
{
    tq_head = tq_tail = 0;
    raw_len = 0;
}

uint32_t plat_seed(void)
{
    return (uint32_t)(time(NULL) ^ (getpid() << 16));
}

unsigned plat_rng(void)
{
    if (rng_state == 0) {
        rng_state = plat_seed();
        if (rng_state == 0) rng_state = 0x9e3779b9u;
    }
    unsigned x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}
