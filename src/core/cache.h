/* Tile cache on disk with a size limit: knows every tile file and its age, deletes the oldest
   when the total passes the limit. Used only by the loader process. */
#ifndef AM_CACHE_H
#define AM_CACHE_H
#include <stdint.h>
#include "core/geo.h"

#define AM_CACHE_TILE_BYTES 65608u   /* one .amt file */
#define AM_CACHE_MB_MIN 10
#define AM_CACHE_MB_MAX 2048
#define AM_CACHE_MB_DEFAULT 200

typedef struct { uint32_t stamp; int32_t x, y; int8_t z; } am_cache_ent;

typedef struct {
    char root[256];
    am_cache_ent *e;
    int n, cap;
    uint32_t bytes, limit;
    /* the scan of what is already on disk goes one drawer per step */
    int scanned, started, nz, iz, nx, ix, cur_z;
    int32_t *zs, *xs;
} am_cache;

void am_cache_init(am_cache *c, const char *root, uint32_t limit_bytes);
void am_cache_free(am_cache *c);
int am_cache_scan_step(am_cache *c);   /* 1 while more is left to scan, 0 when done */
/* A tile file was written (new or refreshed) at stamp. */
void am_cache_put(am_cache *c, const am_tile_id *id, uint32_t stamp);
/* Deletes the oldest tiles until the total is at most 90% of the limit, when it is over. Count deleted. */
int am_cache_trim(am_cache *c);
int am_cache_clear(am_cache *c);       /* deletes every tile and its drawers; count deleted */
#endif
