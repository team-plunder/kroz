/* frontend_headless.h - scripted virtual-clock frontend for tests. */
#ifndef KROZ_FRONTEND_HEADLESS_H
#define KROZ_FRONTEND_HEADLESS_H

void headless_configure(const char *script_path, int max_ms, unsigned seed);
int headless_failures(void);
int headless_shots(void);

#endif
