/* frontend_headless.c - scripted virtual-clock frontend.
 *
 * Script lines:  <time_ms> key <name> | type <text> | shot <file.ppm> | expect <text>
 * Keys: single characters, or enter space esc tab backspace up down left right home end pgup pgdn.
 * Virtual time advances only inside plat_delay_ms() and polling loops, so runs are
 * fast and deterministic.
 */
#include "platform.h"
#include "screen.h"
#include "render.h"
#include "frontend_headless.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { EV_KEY, EV_SHOT, EV_EXPECT, EV_END };

typedef struct {
    long long t;
    int seql;
    int kind;
    int key;
    char arg[512];
} Event;

#define MAX_EVENTS 4096
static Event events[MAX_EVENTS];
static int nevents, next_event;
static long long vnow;
static int configured;
static unsigned rng_state = 12345u;
static int max_ms = 600000;
static int failures;
static int shots;
static int keyq[256];
static int kq_head, kq_tail;

static void die(const char *msg)
{
    fprintf(stderr, "kroz-headless: %s\n", msg);
    exit(2);
}

static int parse_key(const char *s)
{
    if (!strcmp(s, "enter") || !strcmp(s, "return")) return '\r';
    if (!strcmp(s, "space")) return ' ';
    if (!strcmp(s, "esc")) return 27;
    if (!strcmp(s, "tab")) return '\t';
    if (!strcmp(s, "backspace")) return 8;
    if (!strcmp(s, "up")) return K_UP;
    if (!strcmp(s, "down")) return K_DOWN;
    if (!strcmp(s, "left")) return K_LEFT;
    if (!strcmp(s, "right")) return K_RIGHT;
    if (!strcmp(s, "home")) return K_HOME;
    if (!strcmp(s, "end")) return K_END;
    if (!strcmp(s, "pgup")) return K_PGUP;
    if (!strcmp(s, "pgdn")) return K_PGDN;
    if (strlen(s) == 1) return (unsigned char)s[0];
    die("unknown key name in script");
    return 0;
}

static void add_event(long long t, int kind, int key, const char *arg)
{
    if (nevents >= MAX_EVENTS) die("too many script events");
    Event *e = &events[nevents];
    e->t = t;
    e->seql = nevents;
    e->kind = kind;
    e->key = key;
    snprintf(e->arg, sizeof(e->arg), "%s", arg ? arg : "");
    nevents++;
}

static int cmp_event(const void *a, const void *b)
{
    const Event *x = a, *y = b;
    if (x->t != y->t) return x->t < y->t ? -1 : 1;
    return x->seql - y->seql;
}

static void push_key(int k)
{
    int next = (kq_tail + 1) & 255;
    if (next == kq_head) {
        die("key queue overflow");
        return;
    }
    keyq[kq_tail] = k;
    kq_tail = next;
}

static int trace_on(void)
{
    static int v = -1;
    if (v < 0) v = getenv("KROZ_HEADLESS_TRACE") != NULL;
    return v;
}

static int pop_key(void)
{
    int k;
    if (kq_head == kq_tail) return -1;
    k = keyq[kq_head];
    kq_head = (kq_head + 1) & 255;
    if (trace_on())
        fprintf(stderr, "trace: pop key %d at t=%lld\n", k, vnow);
    return k;
}

static void run_event(const Event *e)
{
    switch (e->kind) {
    case EV_KEY:
        if (trace_on())
            fprintf(stderr, "trace: push key %d at t=%lld\n", e->key, vnow);
        push_key(e->key);
        break;
    case EV_SHOT:
        if (trace_on())
            fprintf(stderr, "trace: shot at t=%lld\n", vnow);
        if (render_write_ppm(e->arg, 2) != 0)
            die("cannot write screenshot");
        shots++;
        fprintf(stderr, "kroz-headless: t=%lld shot %s\n", vnow, e->arg);
        break;
    case EV_END:
        fprintf(stderr, "kroz-headless: end at t=%lld, shots=%d failures=%d\n", vnow, shots, failures);
        exit(failures ? 1 : 0);
    case EV_EXPECT: {
        char flat[25 * 81 + 1];
        int p = 0;
        for (int y = 0; y < 25; y++) {
            for (int x = 0; x < 80; x++) {
                unsigned char ch = g_screen.cells[y][x].ch;
                flat[p++] = (ch >= 32 && ch < 127) ? (char)ch : ' ';
            }
            flat[p++] = '\n';
        }
        flat[p] = 0;
        if (!strstr(flat, e->arg)) {
            fprintf(stderr, "kroz-headless: EXPECT FAILED at t=%lld: '%s'\n", vnow, e->arg);
            failures++;
        } else {
            fprintf(stderr, "kroz-headless: expect ok: '%s'\n", e->arg);
        }
        break;
    }
    }
}

static void advance_to(long long target)
{
    if (target > max_ms) {
        fprintf(stderr, "kroz-headless: virtual timeout at %lld ms\n", vnow);
        exit(3);
    }
    while (next_event < nevents && events[next_event].t <= target) {
        const Event *e = &events[next_event++];
        if (e->t > vnow) vnow = e->t;
        run_event(e);
    }
    vnow = target;
}

void headless_configure(const char *script_path, int max_ms_arg, unsigned seed)
{
    FILE *f;
    char line[1024];
    long long t;
    char cmd[64];
    configured = 1;
    if (max_ms_arg > 0) max_ms = max_ms_arg;
    if (seed) rng_state = seed;
    f = fopen(script_path, "r");
    if (!f) die("cannot open script file");
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        char *hash = strchr(p, '#');
        char *nl;
        if (hash) *hash = 0;
        nl = strchr(p, '\n');
        if (nl) *nl = 0;
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p) continue;
        if (sscanf(p, "%lld %63s", &t, cmd) != 2) {
            fprintf(stderr, "kroz-headless: bad line: %s\n", p);
            exit(2);
        }
        {
            char *rest = strstr(p, cmd) + strlen(cmd);
            while (*rest && isspace((unsigned char)*rest)) rest++;
            if (!strcmp(cmd, "key")) {
                add_event(t, EV_KEY, parse_key(rest), NULL);
            } else if (!strcmp(cmd, "type")) {
                for (size_t i = 0; rest[i]; i++)
                    add_event(t + (long long)i * 120, EV_KEY, (unsigned char)rest[i], NULL);
            } else if (!strcmp(cmd, "shot")) {
                add_event(t, EV_SHOT, 0, rest);
            } else if (!strcmp(cmd, "expect")) {
                add_event(t, EV_EXPECT, 0, rest);
            } else if (!strcmp(cmd, "end")) {
                add_event(t, EV_END, 0, NULL);
            } else {
                fprintf(stderr, "kroz-headless: unknown command %s\n", cmd);
                exit(2);
            }
        }
    }
    fclose(f);
    qsort(events, (size_t)nevents, sizeof(Event), cmp_event);
}

int headless_failures(void) { return failures; }
int headless_shots(void) { return shots; }

/* ---- platform API ---- */

void plat_init(void)
{
    if (!configured) die("headless_configure() was not called");
}

void plat_shutdown(void) {}

void plat_present(void) {}

void plat_delay_ms(int ms)
{
    if (ms < 0) ms = 0;
    advance_to(vnow + ms);
}

void plat_sound(int hz) { (void)hz; }
void plat_nosound(void) {}

int plat_keypressed(void)
{
    /* Polling advances the virtual clock by 1 ms so busy-wait loops
     * ("repeat until keypressed") eventually reach the next scripted event. */
    advance_to(vnow + 1);
    return kq_head != kq_tail;
}

int plat_readkey(void)
{
    for (;;) {
        if (kq_head != kq_tail) return pop_key();
        advance_to(vnow + 1);
        if (kq_head != kq_tail) return pop_key();
        if (next_event >= nevents)
            die("blocking key read with no scripted key left");
        advance_to(events[next_event].t);
    }
}

void plat_drain(void)
{
    kq_head = kq_tail = 0;
}

unsigned plat_rng(void)
{
    unsigned x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

unsigned plat_seed(void)
{
    return rng_state;
}
