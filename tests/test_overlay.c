#include <stdlib.h>
#include "t.h"
#include "core/overlay.h"

static const am_overlay_pens pens = { 1, 2, 3, 4, 5, 6 };

void test_overlay_clip(void)
{
    int o[4];
    T_EQ_INT(am_overlay_clip(-10, 5, 110, 5, 100, 10, o), 1);
    T_EQ_INT(o[0], 0);
    T_EQ_INT(o[2], 99);
    T_EQ_INT(am_overlay_clip(-10, -5, -1, -1, 100, 10, o), 0);
    T_EQ_INT(am_overlay_clip(50, -100, 50, 100, 100, 10, o), 1);
    T_EQ_INT(o[1], 0);
    T_EQ_INT(o[3], 9);
    T_EQ_INT(am_overlay_clip(-1e9, 5, 1e9, 5, 100, 10, o), 1);
}

static void view_at(am_view *v, double lat, double lon, int zoom, int w, int h)
{
    am_wpt c;
    am_geo_to_world(lat, lon, &c);
    v->cx = c.x; v->cy = c.y; v->zoom = zoom; v->w = w; v->h = h;
}

void test_overlay_antimeridian(void)
{
    am_gpx g;
    am_view v;
    am_pt p;
    int l;
    uint8_t *px = calloc(400, 100);
    am_gpx_init(&g);
    l = am_gpx_line_new(&g, AM_LINE_TRK, 0);
    memset(&p, 0, sizeof p);
    am_gpx_pt_set(&p, 0, 179.9);
    am_gpx_pts_replace(&g, l, 0, 0, &p, 1);
    am_gpx_pt_set(&p, 0, -179.9);
    am_gpx_pts_replace(&g, l, 1, 0, &p, 1);
    view_at(&v, 0, 179.999, 3, 400, 100);
    am_overlay_invalidate();
    am_overlay_draw(&g, &v, 0, 0, 400, 100, px, 400, &pens, -1, -1);
    T_EQ_INT(px[50 * 400 + 200], 1);   /* the short way, at the window centre */
    T_EQ_INT(px[50 * 400 + 50], 0);    /* not across the whole world */
    T_EQ_INT(px[50 * 400 + 350], 0);
    /* a band in the middle of the buffer: same picture, offset rows */
    memset(px, 0, 400 * 100);
    am_overlay_draw(&g, &v, 0, 40, 400, 20, px, 400, &pens, -1, -1);
    T_EQ_INT(px[10 * 400 + 200], 1);
    free(px);
    am_gpx_free(&g);
    am_overlay_free();
}

void test_overlay_hit(void)
{
    am_gpx g;
    am_view v;
    am_pt p;
    int l, line, pt;
    am_gpx_init(&g);
    l = am_gpx_wpt_line(&g, 1);
    memset(&p, 0, sizeof p);
    am_gpx_pt_set(&p, 52, 21);
    am_gpx_pts_replace(&g, l, 0, 0, &p, 1);
    view_at(&v, 52, 21, 12, 200, 100);
    T_EQ_INT(am_overlay_hit(&g, &v, 102, 51, 6, &line, &pt), 1);
    T_EQ_INT(line, l);
    T_EQ_INT(pt, 0);
    T_EQ_INT(am_overlay_hit(&g, &v, 120, 50, 6, &line, &pt), 0);
    am_gpx_free(&g);
}

void test_overlay_wpt_and_sel(void)
{
    am_gpx g;
    am_view v;
    am_pt p;
    int l;
    uint8_t *px = calloc(200, 100);
    am_gpx_init(&g);
    l = am_gpx_wpt_line(&g, 1);
    memset(&p, 0, sizeof p);
    am_gpx_pt_set(&p, 52, 21);
    am_gpx_pts_replace(&g, l, 0, 0, &p, 1);
    view_at(&v, 52, 21, 12, 200, 100);
    am_overlay_invalidate();
    am_overlay_draw(&g, &v, 0, 0, 200, 100, px, 200, &pens, -1, -1);
    T_EQ_INT(px[50 * 200 + 100], 3);
    am_overlay_invalidate();
    am_overlay_draw(&g, &v, 0, 0, 200, 100, px, 200, &pens, l, 0);
    T_EQ_INT(px[47 * 200 + 100], 4);   /* hollow selection square around it */
    free(px);
    am_gpx_free(&g);
    am_overlay_free();
}

void test_overlay_dense_vertices(void)
{
    am_gpx g;
    am_view v;
    am_pt p;
    int l, k, line_px = 0;
    uint8_t *px = calloc(200, 100);
    am_gpx_init(&g);
    l = am_gpx_line_new(&g, AM_LINE_TRK, 0);
    memset(&p, 0, sizeof p);
    for (k = 0; k < 100; k++) {   /* 100 points along ~40 px: a vertex box at each would hide the line */
        am_gpx_pt_set(&p, 52, 21 + k * 0.00002);
        am_gpx_pts_replace(&g, l, k, 0, &p, 1);
    }
    view_at(&v, 52, 21.001, 15, 200, 100);
    am_overlay_invalidate();
    am_overlay_draw(&g, &v, 0, 0, 200, 100, px, 200, &pens, l, -1);
    for (k = 0; k < 200 * 100; k++) line_px += px[k] == 5;
    T_ASSERT(line_px > 20);   /* the selected-line colour still shows */
    free(px);
    am_gpx_free(&g);
    am_overlay_free();
}

void test_overlay_marks(void)
{
    am_gpx m;
    am_view v;
    am_pt p;
    am_wpt pin;
    int l;
    uint8_t *px = calloc(200, 100);
    am_gpx_init(&m);
    l = am_gpx_line_new(&m, AM_LINE_RTE, 0);
    memset(&p, 0, sizeof p);
    am_gpx_pt_set(&p, 52, 20.999);
    am_gpx_pts_replace(&m, l, 0, 0, &p, 1);
    am_gpx_pt_set(&p, 52, 21.001);
    am_gpx_pts_replace(&m, l, 1, 0, &p, 1);
    view_at(&v, 52, 21, 15, 200, 100);
    am_geo_to_world(52.0005, 21.0005, &pin);
    am_overlay_marks(&v, 0, 0, 200, 100, px, 200, &m.lines[l], 7, &pin, 8, 6);
    T_EQ_INT(px[50 * 200 + 100], 7);           /* measured line through the centre */
    {
        int32_t x, y;
        am_overlay_screen(&v, &pin, &x, &y);
        T_EQ_INT(px[y * 200 + x], 8);           /* the pin */
    }
    memset(px, 0, 200 * 100);
    am_overlay_marks(&v, 0, 0, 200, 100, px, 200, NULL, 7, NULL, 8, 6);   /* nothing to draw */
    for (l = 0; l < 200 * 100 && !px[l]; l++) ;
    T_EQ_INT(l, 200 * 100);
    free(px);
    am_gpx_free(&m);
}
