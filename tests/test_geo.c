#include <math.h>
#include "t.h"
#include "core/geo.h"

void test_geo_roundtrip(void)
{
    am_wpt w;
    double lat, lon;
    am_geo_to_world(52.2297, 21.0122, &w);
    am_world_to_geo(&w, &lat, &lon);
    T_ASSERT(fabs(lat - 52.2297) < 1e-5);
    T_ASSERT(fabs(lon - 21.0122) < 1e-5);
}

void test_geo_corners(void)
{
    am_wpt w;
    am_geo_to_world(0.0, 0.0, &w);
    T_EQ_INT(w.x, 1L << 26);
    T_EQ_INT(w.y, 1L << 26);
    am_geo_to_world(0.0, -180.0, &w);
    T_EQ_INT(w.x, 0);
    am_geo_to_world(89.9, 0.0, &w);   /* clamped to the Mercator limit */
    T_EQ_INT(w.y, 0);
}

void test_tile_wrap(void)
{
    T_EQ_INT(am_tile_wrap(-1, 2), 3);
    T_EQ_INT(am_tile_wrap(4, 2), 0);
    T_EQ_INT(am_tile_wrap(5, 0), 0);
    T_EQ_INT(am_tile_wrap(2, 2), 2);
}
