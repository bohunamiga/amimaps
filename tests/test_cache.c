#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <utime.h>
#include "t.h"
#include "core/cache.h"
#include "core/disk.h"
#include "core/platform.h"

#define CROOT "build/cache_test"

static void wipe(void) { if (system("rm -rf " CROOT) != 0) { } am_mkdir("build"); am_mkdir(CROOT); }

static void tile_at(int z, int x, int y, long age_s)
{
    static uint8_t px[65536];
    am_tile_meta m;
    am_tile_id id;
    char p[128];
    struct utimbuf ut;
    memset(&m, 0, sizeof m);
    id.z = z; id.x = x; id.y = y;
    T_EQ_INT(am_disk_save(CROOT, &id, px, &m), 0);
    snprintf(p, sizeof p, CROOT "/%d/%d/%d.amt", z, x, y);
    ut.actime = ut.modtime = time(NULL) - age_s;
    utime(p, &ut);
}

static int exists(int z, int x, int y)
{
    char p[128];
    struct stat st;
    snprintf(p, sizeof p, CROOT "/%d/%d/%d.amt", z, x, y);
    return stat(p, &st) == 0;
}

static void scan_all(am_cache *c) { int guard = 0; while (am_cache_scan_step(c) && guard++ < 1000) ; }

void test_cache_scan_and_trim_oldest(void)
{
    am_cache c;
    wipe();
    tile_at(10, 1, 1, 500);
    tile_at(10, 1, 2, 400);
    tile_at(10, 2, 1, 300);
    tile_at(12, 5, 5, 200);
    tile_at(12, 5, 6, 100);
    am_cache_init(&c, CROOT, 3 * AM_CACHE_TILE_BYTES);
    scan_all(&c);
    T_EQ_INT(c.n, 5);
    T_EQ_INT((long)c.bytes, 5L * AM_CACHE_TILE_BYTES);
    T_EQ_INT(am_cache_trim(&c), 3);       /* down to 90% of 3 tiles: 2 stay */
    T_EQ_INT(exists(10, 1, 1) + exists(10, 1, 2) + exists(10, 2, 1), 0);
    T_EQ_INT(exists(12, 5, 5) + exists(12, 5, 6), 2);
    T_EQ_INT((long)c.bytes, 2L * AM_CACHE_TILE_BYTES);
    T_EQ_INT(am_cache_trim(&c), 0);       /* under the limit: nothing */
    am_cache_free(&c);
}

void test_cache_put_during_scan_counts_once(void)
{
    am_cache c;
    am_tile_id id;
    wipe();
    tile_at(8, 3, 3, 100);
    tile_at(8, 3, 4, 100);
    am_cache_init(&c, CROOT, 100 * AM_CACHE_TILE_BYTES);
    id.z = 8; id.x = 3; id.y = 3;
    am_cache_put(&c, &id, am_now());      /* refreshed before the scan reached it */
    id.y = 9;
    tile_at(8, 3, 9, 0);
    am_cache_put(&c, &id, am_now());      /* new tile */
    scan_all(&c);
    T_EQ_INT(c.n, 3);
    T_EQ_INT((long)c.bytes, 3L * AM_CACHE_TILE_BYTES);
    am_cache_put(&c, &id, am_now());      /* after the scan: refresh of a known tile */
    T_EQ_INT(c.n, 3);
    am_cache_free(&c);
}

void test_cache_clear_and_empty_root(void)
{
    am_cache c;
    struct stat st;
    wipe();
    tile_at(5, 1, 1, 10);
    tile_at(6, 2, 2, 10);
    am_cache_init(&c, CROOT, 100 * AM_CACHE_TILE_BYTES);
    T_EQ_INT(am_cache_clear(&c), 2);
    T_EQ_INT(c.n, 0);
    T_EQ_INT((long)c.bytes, 0);
    T_ASSERT(stat(CROOT "/5", &st) != 0 && stat(CROOT "/6", &st) != 0);
    T_ASSERT(stat(CROOT, &st) == 0);      /* the drawer itself stays */
    scan_all(&c);
    T_EQ_INT(c.n, 0);
    am_cache_free(&c);
    am_cache_init(&c, "build/no_such_cache_dir", 1);   /* missing drawer: empty, no crash */
    scan_all(&c);
    T_EQ_INT(c.n, 0);
    am_cache_free(&c);
}
