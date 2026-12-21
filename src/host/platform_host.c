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

#include <stdio.h>
#include <stdlib.h>

struct am_file { FILE *f; };

am_file *am_fopen(const char *path, int write)
{
    am_file *f = malloc(sizeof *f);
    if (!f) return NULL;
    f->f = fopen(path, write ? "wb" : "rb");
    if (!f->f) { free(f); return NULL; }
    return f;
}

long am_fread(am_file *f, void *buf, long n)
{
    size_t r = fread(buf, 1, (size_t)n, f->f);
    return ferror(f->f) ? -1 : (long)r;
}

long am_fwrite(am_file *f, const void *buf, long n)
{
    return fwrite(buf, 1, (size_t)n, f->f) == (size_t)n ? n : -1;
}

int am_fseek(am_file *f, long pos) { return fseek(f->f, pos, SEEK_SET) ? -1 : 0; }

long am_fsize(am_file *f)
{
    long cur = ftell(f->f), end;
    fseek(f->f, 0, SEEK_END);
    end = ftell(f->f);
    fseek(f->f, cur, SEEK_SET);
    return end;
}

int am_fclose(am_file *f)
{
    int rc;
    if (!f) return -1;
    rc = fclose(f->f);
    free(f);
    return rc ? -1 : 0;
}

int am_freplace(const char *tmp, const char *path) { return rename(tmp, path) ? -1 : 0; }
