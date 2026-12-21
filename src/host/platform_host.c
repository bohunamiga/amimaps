#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <sys/stat.h>
#include <time.h>
#include "core/platform.h"

#define AMIGA_EPOCH_OFFSET 252460800u /* 1978-01-01 minus 1970-01-01 */

int am_mkdir(const char *path)
{
    if (mkdir(path, 0755) == 0 || errno == EEXIST) return 0;
    return -1;
}

uint32_t am_now(void)
{
    return (uint32_t)time(NULL) - AMIGA_EPOCH_OFFSET;
}

uint32_t am_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000u + ts.tv_nsec / 1000000u);
}
