/* Tile files on disk: <root>/<z>/<x>/<y>.amt = "AMT1", u32 fetched (BE), etag[64], 65536 map indices. */
#ifndef AM_DISK_H
#define AM_DISK_H
#include <stdint.h>
#include "core/geo.h"

#define AM_TILE_TTL 604800u     /* 7 days */

typedef struct { uint32_t fetched; char etag[64]; } am_tile_meta;

int am_disk_load(const char *root, const am_tile_id *id, uint8_t px[65536], am_tile_meta *meta); /* 0 ok, -1 absent/corrupt */
int am_disk_load_meta(const char *root, const am_tile_id *id, am_tile_meta *meta);
int am_disk_save(const char *root, const am_tile_id *id, const uint8_t px[65536], const am_tile_meta *meta);
int am_disk_touch(const char *root, const am_tile_id *id, uint32_t fetched);
int am_tile_fresh(const am_tile_meta *m, uint32_t now);
#endif
