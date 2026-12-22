#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "t.h"
#include "core/tools.h"
#include "core/cache.h"
#include "core/platform.h"

#define DIR "build/tools_srtm"

static void hgt_flat(int v)   /* SRTM3 tile N52E021, every sample = v */
{
    FILE *f;
    static unsigned char row[1201 * 2];
    int r, c;
    am_mkdir("build");
    am_mkdir(DIR);
    f = fopen(DIR "/N52E021.hgt", "wb");
    for (c = 0; c < 1201; c++) { row[2 * c] = (unsigned char)(v >> 8); row[2 * c + 1] = (unsigned char)v; }
    for (r = 0; r < 1201; r++) fwrite(row, 1, sizeof row, f);
    fclose(f);
}

static int straight(am_gpx *g, int kind, int n, double lat)
{
    am_pt p;
    int l = am_gpx_line_new(g, kind, 0), k;
    memset(&p, 0, sizeof p);
    for (k = 0; k < n; k++) {
        am_gpx_pt_set(&p, lat, 21.1 + k * 0.001);
        am_gpx_pts_replace(g, l, k, 0, &p, 1);
    }
    return l;
}

void test_tool_fill_all_and_undo(void)
{
    am_gpx g;
    am_edit *e = am_edit_new();
    am_srtm *s;
    int a, b;
    hgt_flat(150);
    s = am_srtm_open(DIR);
    am_gpx_init(&g);
    a = straight(&g, AM_LINE_TRK, 5, 52.5);
    b = straight(&g, AM_LINE_RTE, 3, 52.6);
    g.lines[a].pts[0].ele = 99;
    g.lines[a].pts[0].flags |= AM_PT_ELE;
    T_EQ_INT(am_tool_fill(e, &g, s, -1, 0), 7);              /* the GPS height stays */
    T_ASSERT(fabs(g.lines[a].pts[0].ele - 99) < 1e-9);
    T_ASSERT(fabs(g.lines[b].pts[2].ele - 150) < 1e-9);
    T_EQ_INT(am_tool_fill(e, &g, s, a, 1), 5);               /* overwrite, one line */
    T_ASSERT(fabs(g.lines[a].pts[0].ele - 150) < 1e-9);
    T_EQ_INT(am_edit_undo(e, &g), 1);
    T_ASSERT(fabs(g.lines[a].pts[0].ele - 99) < 1e-9);
    am_srtm_close(s);
    am_edit_free(e);
    am_gpx_free(&g);
}

void test_tool_simplify_and_smooth(void)
{
    am_gpx g;
    am_edit *e = am_edit_new();
    int l, before = 0, k;
    am_gpx_init(&g);
    l = straight(&g, AM_LINE_TRK, 50, 52.5);
    T_EQ_INT(am_tool_simplify(e, &g, l, 10, &before), 2);    /* a straight line keeps its ends */
    T_EQ_INT(before, 50);
    T_EQ_INT(g.lines[l].n, 2);
    T_EQ_INT(am_edit_undo(e, &g), 1);
    T_EQ_INT(g.lines[l].n, 50);
    for (k = 0; k < 50; k++) { g.lines[l].pts[k].ele = k % 2 ? 110 : 90; g.lines[l].pts[k].flags |= AM_PT_ELE; }
    T_EQ_INT(am_tool_smooth(e, &g, -1, 5), 1);
    T_ASSERT(fabs(g.lines[l].pts[25].ele - 100) < 5);
    T_EQ_INT(am_edit_undo(e, &g), 1);
    T_ASSERT(fabs(g.lines[l].pts[25].ele - 110) < 1e-9);
    am_edit_free(e);
    am_gpx_free(&g);
}

void test_tool_stats_text(void)
{
    am_gpx g;
    am_stats s;
    char txt[400];
    am_gpx_init(&g);
    straight(&g, AM_LINE_TRK, 11, 52.5);
    straight(&g, AM_LINE_TRK, 11, 52.6);
    am_gpx_wpt_line(&g, 1);
    am_tool_stats(&g, -1, &s);
    T_EQ_INT(s.points, 22);
    T_ASSERT(fabs(s.length_m - 10 * (am_dist_m(52.5, 21.1, 52.5, 21.101) + am_dist_m(52.6, 21.1, 52.6, 21.101))) < 1);
    T_ASSERT(am_tool_format_stats(&s, NULL, txt, sizeof txt) > 0);
    T_ASSERT(strstr(txt, "1.3") != NULL);   /* about 1.36 km */
    am_gpx_free(&g);
}

void test_prefs_roundtrip(void)
{
    am_prefs a, b;
    am_mkdir("build");
    am_prefs_defaults(&a, "Work:AmiMaps");
    T_ASSERT(strcmp(a.cache, "Work:AmiMaps/Cache") == 0);
    T_ASSERT(strcmp(a.srtm, "Work:AmiMaps/SRTM") == 0);
    strcpy(a.srtm, "DH1:Maps/SRTM 3");
    T_EQ_INT(am_prefs_save(&a, "build/prefs_test"), 0);
    am_prefs_defaults(&b, "X:");
    T_EQ_INT(am_prefs_load(&b, "build/prefs_test"), 0);
    T_ASSERT(strcmp(b.srtm, "DH1:Maps/SRTM 3") == 0);
    T_ASSERT(strcmp(b.cache, "Work:AmiMaps/Cache") == 0);
    T_EQ_INT(b.cache_on, 1);
    T_EQ_INT(b.cache_mb, AM_CACHE_MB_DEFAULT);
    a.cache_on = 0; a.cache_mb = 64;
    T_EQ_INT(am_prefs_save(&a, "build/prefs_test"), 0);
    T_EQ_INT(am_prefs_load(&b, "build/prefs_test"), 0);
    T_EQ_INT(b.cache_on, 0);
    T_EQ_INT(b.cache_mb, 64);
    {   /* a 0.2 file has two lines: cache settings keep their defaults; limits are clamped */
        FILE *f = fopen("build/prefs_old", "w");
        fputs("A:Cache\nB:SRTM\n", f);
        fclose(f);
        am_prefs_defaults(&b, "X:");
        T_EQ_INT(am_prefs_load(&b, "build/prefs_old"), 0);
        T_EQ_INT(b.cache_on, 1);
        T_EQ_INT(b.cache_mb, AM_CACHE_MB_DEFAULT);
        f = fopen("build/prefs_old", "w");
        fputs("A:Cache\nB:SRTM\n1\n999999\n", f);
        fclose(f);
        T_EQ_INT(am_prefs_load(&b, "build/prefs_old"), 0);
        T_EQ_INT(b.cache_mb, AM_CACHE_MB_MAX);
    }
    T_ASSERT(am_prefs_load(&b, "build/no_such_prefs") != 0);
    T_ASSERT(strcmp(b.cache, "A:Cache") == 0);   /* a failed load keeps what was there */
}
