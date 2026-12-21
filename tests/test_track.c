#include <stdlib.h>
#include <math.h>
#include "t.h"
#include "core/track.h"

static am_line line_of(am_pt *pts, int n)
{
    am_line l;
    memset(&l, 0, sizeof l);
    l.kind = AM_LINE_TRK;
    l.pts = pts;
    l.n = l.cap = n;
    return l;
}

void test_dist_known(void)
{
    double d = am_dist_m(52.2297, 21.0122, 50.0647, 19.9450);
    T_ASSERT(d > 251000 && d < 253000);
    T_ASSERT(am_dist_m(10, 10, 10, 10) == 0);
    /* across 180 degrees: short way */
    T_ASSERT(am_dist_m(0, 179.9, 0, -179.9) < 23000);
}

void test_stats_climb(void)
{
    static const double ele[] = { 100, 102, 110, 105, 120 };
    am_pt p[5];
    am_line l;
    am_stats s;
    int i;
    memset(p, 0, sizeof p);
    for (i = 0; i < 5; i++) { am_gpx_pt_set(&p[i], 50, 20 + i * 0.001); p[i].ele = ele[i]; p[i].flags = AM_PT_ELE; }
    l = line_of(p, 5);
    am_track_stats(&l, AM_NOISE_M, &s);
    T_EQ_INT((int)lround(s.ascent_m), 25);
    T_EQ_INT((int)lround(s.descent_m), 5);
    T_EQ_INT((int)s.ele_min, 100);
    T_EQ_INT((int)s.ele_max, 120);
    T_EQ_INT(s.has_ele, 1);
    T_EQ_INT(s.has_time, 0);
    T_EQ_INT(s.points, 5);
    T_ASSERT(fabs(s.length_m - 4 * am_dist_m(50, 20, 50, 20.001)) < 0.01);
}

void test_stats_time(void)
{
    am_pt p[2];
    am_line l;
    am_stats s;
    memset(p, 0, sizeof p);
    am_gpx_pt_set(&p[0], 0, 0);
    am_gpx_pt_set(&p[1], 0, 0.1);          /* about 11.1 km */
    p[0].time = 1000; p[1].time = 1000 + 3600;
    p[0].flags = p[1].flags = AM_PT_TIME;
    l = line_of(p, 2);
    am_track_stats(&l, AM_NOISE_M, &s);
    T_EQ_INT(s.has_time, 1);
    T_EQ_INT(s.duration_s, 3600);
    T_ASSERT(s.speed_kmh > 11.0 && s.speed_kmh < 11.2);
    T_EQ_INT(s.has_ele, 0);
}

void test_simplify_line(void)
{
    am_pt p[100];
    uint8_t keep[100];
    am_line l;
    int i;
    memset(p, 0, sizeof p);
    for (i = 0; i < 100; i++) am_gpx_pt_set(&p[i], 50, 20 + i * 0.0001);
    l = line_of(p, 100);
    T_EQ_INT(am_track_simplify(&l, 10, keep), 2);
    T_ASSERT(keep[0] && keep[99] && !keep[50]);
    /* zigzag: every point 50 m off the line, 10 m tolerance keeps all */
    for (i = 0; i < 50; i++) am_gpx_pt_set(&p[i], 50 + (i & 1) * 0.00045, 20 + i * 0.001);
    l = line_of(p, 50);
    T_EQ_INT(am_track_simplify(&l, 10, keep), 50);
    l = line_of(p, 1);
    T_EQ_INT(am_track_simplify(&l, 10, keep), 1);
}

void test_smooth_window(void)
{
    static const double ele[] = { 0, 0, 9, 0, 0 };
    am_pt p[5];
    double out[5];
    uint8_t has[5];
    am_line l;
    int i;
    memset(p, 0, sizeof p);
    for (i = 0; i < 5; i++) { am_gpx_pt_set(&p[i], 50, 20); p[i].ele = ele[i]; p[i].flags = i == 4 ? 0 : AM_PT_ELE; }
    l = line_of(p, 5);
    am_track_smooth(&l, 3, out, has);
    T_ASSERT(fabs(out[2] - 3) < 1e-9);
    T_ASSERT(fabs(out[1] - 3) < 1e-9);
    T_ASSERT(fabs(out[3] - 4.5) < 1e-9);   /* neighbour without elevation is skipped */
    T_EQ_INT(has[4], 0);
    T_EQ_INT(has[0], 1);
}

void test_profile(void)
{
    am_pt p[3];
    double d[3], e[3];
    int idx[3];
    am_line l;
    memset(p, 0, sizeof p);
    am_gpx_pt_set(&p[0], 50, 20); p[0].ele = 1; p[0].flags = AM_PT_ELE;
    am_gpx_pt_set(&p[1], 50, 20.01);
    am_gpx_pt_set(&p[2], 50, 20.02); p[2].ele = 3; p[2].flags = AM_PT_ELE;
    l = line_of(p, 3);
    T_EQ_INT(am_track_profile(&l, d, e, idx), 2);
    T_ASSERT(d[0] == 0 && fabs(d[1] - 2 * am_dist_m(50, 20, 50, 20.01)) < 0.01);
    T_EQ_INT(idx[1], 2);
}
