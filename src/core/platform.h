/* Small platform layer: implemented in src/host (Linux, tests) and src/amiga. */
#ifndef AM_PLATFORM_H
#define AM_PLATFORM_H
#include <stdint.h>
int am_mkdir(const char *path);   /* 0 when created or already exists */
uint32_t am_now(void);            /* seconds since 1978-01-01 (Amiga epoch) */
uint32_t am_ms(void);             /* milliseconds from an arbitrary start, for measurements */
#endif
