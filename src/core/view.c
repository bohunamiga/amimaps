#include "core/view.h"

#define WORLD ((int32_t)AM_TILE << AM_ZMAX)

static void normalise(am_view *v)
{
    int s = AM_ZMAX - v->zoom;
    int32_t half = ((int32_t)v->h / 2) << s;
    v->cx &= WORLD - 1;
    if (2 * half >= WORLD) v->cy = WORLD / 2;
    else if (v->cy < half) v->cy = half;
    else if (v->cy > WORLD - half) v->cy = WORLD - half;
}

void am_view_pan(am_view *v, int dx, int dy)
{
    int s = AM_ZMAX - v->zoom;
    int64_t y = (int64_t)v->cy + ((int64_t)dy * ((int64_t)1 << s));
    if (y < 0) y = 0;
    if (y > WORLD) y = WORLD;
    v->cx = (int32_t)(((int64_t)v->cx + ((int64_t)dx * ((int64_t)1 << s))) & (WORLD - 1));
    v->cy = (int32_t)y;
    normalise(v);
}

void am_view_screen_to_world(const am_view *v, int sx, int sy, am_wpt *out)
{
    int s = AM_ZMAX - v->zoom;
    out->x = (int32_t)(((int64_t)v->cx + ((int64_t)(sx - v->w / 2) * ((int64_t)1 << s))) & (WORLD - 1));
    out->y = (int32_t)((int64_t)v->cy + ((int64_t)(sy - v->h / 2) * ((int64_t)1 << s)));
}

void am_view_zoom_at(am_view *v, int zoom, int sx, int sy)
{
    am_wpt p;
    int s;
    if (zoom < 0) zoom = 0;
    if (zoom > AM_ZMAX) zoom = AM_ZMAX;
    am_view_screen_to_world(v, sx, sy, &p);
    v->zoom = zoom;
    s = AM_ZMAX - zoom;
    v->cx = (int32_t)(((int64_t)p.x - ((int64_t)(sx - v->w / 2) * ((int64_t)1 << s))) & (WORLD - 1));
    v->cy = (int32_t)((int64_t)p.y - ((int64_t)(sy - v->h / 2) * ((int64_t)1 << s)));
    normalise(v);
}

/* Floor division for possibly negative pixel positions. */
static int32_t fdiv(int32_t a, int32_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

static int contains(const am_tile_id *t, int n, const am_tile_id *id)
{
    int i;
    for (i = 0; i < n; i++)
        if (t[i].x == id->x && t[i].y == id->y && t[i].z == id->z) return 1;
    return 0;
}

/* Adds tiles of [x0..x1]x[y0..y1] that are not inside the inner box, nearest to (px,py) first. */
static int add_box(const am_view *v, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                   int32_t ix0, int32_t iy0, int32_t ix1, int32_t iy1,
                   int32_t px, int32_t py, am_tile_id *out, int n, int max)
{
    int32_t tiles = (int32_t)1 << v->zoom;
    for (;;) {
        int64_t best = -1;
        am_tile_id pick = { 0, 0, 0 };
        int32_t x, y;
        for (y = y0; y <= y1; y++) {
            if (y < 0 || y >= tiles) continue;
            for (x = x0; x <= x1; x++) {
                am_tile_id id;
                int64_t dx, dy, d;
                if (x >= ix0 && x <= ix1 && y >= iy0 && y <= iy1) continue;
                id.z = v->zoom; id.x = am_tile_wrap(x, v->zoom); id.y = y;
                if (contains(out, n, &id)) continue;
                dx = (int64_t)x * AM_TILE + AM_TILE / 2 - px;
                dy = (int64_t)y * AM_TILE + AM_TILE / 2 - py;
                d = dx * dx + dy * dy;
                if (best < 0 || d < best) { best = d; pick = id; }
            }
        }
        if (best < 0 || n >= max) return n;
        out[n++] = pick;
    }
}

int am_view_wanted(const am_view *v, int rings, am_tile_id *out, int max)
{
    int s = AM_ZMAX - v->zoom;
    int32_t px = v->cx >> s, py = v->cy >> s;
    int32_t x0 = fdiv(px - v->w / 2, AM_TILE), x1 = fdiv(px - v->w / 2 + v->w - 1, AM_TILE);
    int32_t y0 = fdiv(py - v->h / 2, AM_TILE), y1 = fdiv(py - v->h / 2 + v->h - 1, AM_TILE);
    int n = add_box(v, x0, y0, x1, y1, 1, 1, 0, 0, px, py, out, 0, max);
    if (rings > 0)
        n = add_box(v, x0 - rings, y0 - rings, x1 + rings, y1 + rings, x0, y0, x1, y1, px, py, out, n, max);
    return n;
}

int am_view_grid9(const am_view *v, am_tile_id out[81])
{
    int s = AM_ZMAX - v->zoom;
    int32_t px = v->cx >> s, py = v->cy >> s;
    int32_t tx = fdiv(px, AM_TILE), ty = fdiv(py, AM_TILE);
    return add_box(v, tx - 4, ty - 4, tx + 4, ty + 4, 1, 1, 0, 0, px, py, out, 0, 81);
}
