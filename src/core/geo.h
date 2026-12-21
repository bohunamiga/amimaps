/* Web Mercator: geographic coordinates <-> world pixels at the deepest zoom. */
#ifndef AM_GEO_H
#define AM_GEO_H
#include <stdint.h>

#define AM_ZMAX 19
#define AM_TILE 256

typedef struct { int32_t x, y; } am_wpt;            /* world pixel at zoom AM_ZMAX */
typedef struct { int z; int32_t x, y; } am_tile_id;

void am_geo_to_world(double lat, double lon, am_wpt *out); /* lat clamped to +-85.05112878 */
void am_world_to_geo(const am_wpt *w, double *lat, double *lon);
int32_t am_tile_wrap(int32_t x, int z);              /* x mod 2^z, result 0..2^z-1 */
#endif
