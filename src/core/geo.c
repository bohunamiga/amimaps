#include <math.h>
#include "core/geo.h"

#define WORLD ((double)((int32_t)AM_TILE << AM_ZMAX))
#define LAT_MAX 85.05112878
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

void am_geo_to_world(double lat, double lon, am_wpt *out)
{
    double s, x, y;
    if (lat > LAT_MAX) lat = LAT_MAX;
    if (lat < -LAT_MAX) lat = -LAT_MAX;
    x = (lon + 180.0) / 360.0 * WORLD;
    s = sin(lat * M_PI / 180.0);
    y = (0.5 - log((1.0 + s) / (1.0 - s)) / (4.0 * M_PI)) * WORLD;
    if (y < 0) y = 0;
    if (y > WORLD - 1) y = WORLD - 1;
    out->x = (int32_t)floor(x) & (((int32_t)AM_TILE << AM_ZMAX) - 1);
    out->y = (int32_t)floor(y);
}

void am_world_to_geo(const am_wpt *w, double *lat, double *lon)
{
    double n = M_PI - 2.0 * M_PI * ((double)w->y + 0.5) / WORLD;
    *lon = ((double)w->x + 0.5) / WORLD * 360.0 - 180.0;
    *lat = 180.0 / M_PI * atan(0.5 * (exp(n) - exp(-n)));
}

int32_t am_tile_wrap(int32_t x, int z)
{
    return x & ((1L << z) - 1);
}
