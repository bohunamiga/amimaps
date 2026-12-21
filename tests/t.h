/* Minimal test harness: no dependencies. */
#ifndef T_H
#define T_H
#include <stdio.h>
#include <string.h>

extern int t_failed_asserts;

#define T_ASSERT(c) do { if (!(c)) { \
    printf("  %s:%d: assertion failed: %s\n", __FILE__, __LINE__, #c); \
    t_failed_asserts++; return; } } while (0)
#define T_EQ_INT(a, b) do { long long t_a = (long long)(a), t_b = (long long)(b); if (t_a != t_b) { \
    printf("  %s:%d: %s == %lld, expected %s == %lld\n", __FILE__, __LINE__, #a, t_a, #b, t_b); \
    t_failed_asserts++; return; } } while (0)
#define T_EQ_MEM(a, b, n) do { if (memcmp((a), (b), (n)) != 0) { \
    printf("  %s:%d: memory differs: %s vs %s\n", __FILE__, __LINE__, #a, #b); \
    t_failed_asserts++; return; } } while (0)

void t_run(const char *name, void (*fn)(void));
#define T_RUN(fn) do { void fn(void); t_run(#fn, fn); } while (0)
#endif
