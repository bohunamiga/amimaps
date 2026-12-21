#include <stdlib.h>
#include "t.h"
#include "core/view.h"

#define WORLD (AM_TILE << AM_ZMAX)

static am_view warsaw(void)
{
    am_view v;
    am_wpt w;
    am_geo_to_world(52.2297, 21.0122, &w);
    v.cx = w.x; v.cy = w.y; v.zoom = 12; v.w = 640; v.h = 400;
    return v;
}

void test_view_pan_wraps_x(void)
{
    am_view v = warsaw();
    v.zoom = 3;                        /* world = 2048 px */
    v.cx = WORLD - (10 << 16);         /* 10 px left of the antimeridian at z=3 */
    am_view_pan(&v, 20, 0);
    T_EQ_INT(v.cx, 10 << 16);
}

void test_view_pan_clamps_pole(void)
{
    am_view v = warsaw();
    am_view_pan(&v, 0, -10000000);
    T_EQ_INT(v.cy, 200 << (AM_ZMAX - 12));
    am_view_pan(&v, 0, 10000000);
    T_EQ_INT(v.cy, WORLD - (200 << (AM_ZMAX - 12)));
}

void test_view_small_world_centred(void)
{
    am_view v = warsaw();
    v.zoom = 0;                        /* world 256 px < window 400 px */
    am_view_pan(&v, 0, 50);
    T_EQ_INT(v.cy, WORLD / 2);
}

void test_view_zoom_keeps_point(void)
{
    am_view v = warsaw();
    am_wpt before, after;
    am_view_screen_to_world(&v, 100, 50, &before);
    am_view_zoom_at(&v, 13, 100, 50);
    T_EQ_INT(v.zoom, 13);
    am_view_screen_to_world(&v, 100, 50, &after);
    T_ASSERT(labs((long)(after.x - before.x)) <= (1L << (AM_ZMAX - 13)));
    T_ASSERT(labs((long)(after.y - before.y)) <= (1L << (AM_ZMAX - 13)));
    am_view_zoom_at(&v, 11, 100, 50);
    am_view_screen_to_world(&v, 100, 50, &after);
    T_ASSERT(labs((long)(after.x - before.x)) <= (1L << (AM_ZMAX - 11)));
}

void test_view_zoom_limits(void)
{
    am_view v = warsaw();
    am_view_zoom_at(&v, 25, 320, 200);
    T_EQ_INT(v.zoom, AM_ZMAX);
    am_view_zoom_at(&v, -3, 320, 200);
    T_EQ_INT(v.zoom, 0);
}

static int has_dup(const am_tile_id *t, int n)
{
    int i, j;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (t[i].z == t[j].z && t[i].x == t[j].x && t[i].y == t[j].y) return 1;
    return 0;
}

void test_view_wanted_order(void)
{
    am_view v = warsaw();
    am_tile_id t[128];
    int s = AM_ZMAX - v.zoom, nvis, nall;
    nvis = am_view_wanted(&v, 0, t, 128);
    T_ASSERT(nvis >= 6 && nvis <= 12);   /* 640x400 covers 3-4 x 2-3 tiles */
    T_EQ_INT(t[0].x, (v.cx >> s) / AM_TILE);
    T_EQ_INT(t[0].y, (v.cy >> s) / AM_TILE);
    T_ASSERT(!has_dup(t, nvis));
    nall = am_view_wanted(&v, 1, t, 128);
    T_ASSERT(nall > nvis);
    T_ASSERT(!has_dup(t, nall));
    T_EQ_INT(am_view_wanted(&v, 1, t, 5), 5);   /* respects max */
}

void test_view_wanted_zoom0(void)
{
    am_view v = warsaw();
    am_tile_id t[16];
    v.zoom = 0;
    am_view_pan(&v, 0, 0);
    T_EQ_INT(am_view_wanted(&v, 1, t, 16), 1);
    T_EQ_INT(t[0].x, 0);
    T_EQ_INT(t[0].y, 0);
}

void test_view_grid9_count(void)
{
    am_view v = warsaw();
    am_tile_id t[81];
    T_EQ_INT(am_view_grid9(&v, t), 81);
    T_ASSERT(!has_dup(t, 81));
    v.cy = 200 << (AM_ZMAX - 12);      /* north edge of the world */
    T_EQ_INT(am_view_grid9(&v, t), 45); /* rows -4..-1 skipped */
}
