#include <stdlib.h>
#include <string.h>
#include "core/overlay.h"

#define CHUNK 64

/* Per line, the world-y range (deepest zoom) of each run of CHUNK segments: bands skip runs they do not touch. */
static struct { int valid, nlines, *first; int32_t (*box)[2]; int nbox; } idx;

void am_overlay_free(void)
{
    free(idx.first);
    free(idx.box);
    memset(&idx, 0, sizeof idx);
}

void am_overlay_invalidate(void) { idx.valid = 0; }

static int build(const am_gpx *g)
{
    int i, n = 0;
    am_overlay_free();
    for (i = 0; i < g->n; i++) n += (g->lines[i].n + CHUNK - 1) / CHUNK;
    idx.first = malloc((g->n + 1) * sizeof *idx.first);
    idx.box = malloc((n ? n : 1) * sizeof *idx.box);
    if (!idx.first || !idx.box) { am_overlay_free(); return -1; }
    for (i = 0, n = 0; i < g->n; i++) {
        const am_line *l = &g->lines[i];
        int c;
        idx.first[i] = n;
        for (c = 0; c * CHUNK < l->n; c++, n++) {
            int a = c * CHUNK, b = a + CHUNK < l->n - 1 ? a + CHUNK : l->n - 1, k;
            int32_t lo = l->pts[a].w.y, hi = lo;
            for (k = a + 1; k <= b; k++) {
                if (l->pts[k].w.y < lo) lo = l->pts[k].w.y;
                if (l->pts[k].w.y > hi) hi = l->pts[k].w.y;
            }
            idx.box[n][0] = lo;
            idx.box[n][1] = hi;
        }
    }
    idx.first[g->n] = n;
    idx.nlines = g->n;
    idx.nbox = n;
    idx.valid = 1;
    return 0;
}

void am_overlay_screen(const am_view *v, const am_wpt *w, int32_t *sx, int32_t *sy)
{
    int s = AM_ZMAX - v->zoom;
    int64_t W = (int64_t)AM_TILE << v->zoom;
    int64_t ox = (int64_t)(v->cx >> s) - v->w / 2, oy = (int64_t)(v->cy >> s) - v->h / 2;
    int64_t x = (int64_t)(w->x >> s) - ox - v->w / 2 + W / 2;
    x %= W;
    if (x < 0) x += W;
    *sx = (int32_t)(x - W / 2 + v->w / 2);
    *sy = (int32_t)((w->y >> s) - oy);
}

int am_overlay_clip(double x0, double y0, double x1, double y1, int w, int h, int *out)
{
    double t0 = 0, t1 = 1, dx = x1 - x0, dy = y1 - y0;
    double p[4], q[4];
    int i;
    p[0] = -dx; q[0] = x0;
    p[1] = dx;  q[1] = w - 1 - x0;
    p[2] = -dy; q[2] = y0;
    p[3] = dy;  q[3] = h - 1 - y0;
    for (i = 0; i < 4; i++) {
        if (p[i] == 0) { if (q[i] < 0) return 0; continue; }
        {
            double t = q[i] / p[i];
            if (p[i] < 0) { if (t > t1) return 0; if (t > t0) t0 = t; }
            else { if (t < t0) return 0; if (t < t1) t1 = t; }
        }
    }
    out[0] = (int)(x0 + t0 * dx + 0.5); out[1] = (int)(y0 + t0 * dy + 0.5);
    out[2] = (int)(x0 + t1 * dx + 0.5); out[3] = (int)(y0 + t1 * dy + 0.5);
    for (i = 0; i < 4; i++) {
        int m = (i & 1) ? h - 1 : w - 1;
        if (out[i] < 0) out[i] = 0;
        if (out[i] > m) out[i] = m;
    }
    return 1;
}

typedef struct { uint8_t *px; int stride, x0, y0, w, h; } canvas;

static void plot(const canvas *c, int x, int y, uint8_t pen)
{
    x -= c->x0;
    y -= c->y0;
    if (x >= 0 && x < c->w && y >= 0 && y < c->h) c->px[y * c->stride + x] = pen;
}

/* 2 px wide line between map-area points. */
static void seg(const canvas *c, int32_t ax, int32_t ay, int32_t bx, int32_t by, uint8_t pen)
{
    int o[4], dx, dy, sx, sy, err, x, y;
    /* clip to the canvas with a 1 px margin (the second pixel row of the width) */
    if (!am_overlay_clip(ax - (c->x0 - 1), ay - (c->y0 - 1), bx - (c->x0 - 1), by - (c->y0 - 1), c->w + 2, c->h + 2, o)) return;
    x = o[0] + c->x0 - 1; y = o[1] + c->y0 - 1;
    bx = o[2] + c->x0 - 1; by = o[3] + c->y0 - 1;
    dx = abs(bx - x); dy = -abs(by - y);
    sx = x < bx ? 1 : -1; sy = y < by ? 1 : -1;
    err = dx + dy;
    for (;;) {
        plot(c, x, y, pen);
        if (dx > -dy) plot(c, x, y + 1, pen); else plot(c, x + 1, y, pen);
        if (x == bx && y == by) break;
        {
            int e2 = 2 * err;
            if (e2 >= dy) { err += dy; x += sx; }
            if (e2 <= dx) { err += dx; y += sy; }
        }
    }
}

static void box(const canvas *c, int32_t x, int32_t y, int r, uint8_t pen, int filled)
{
    int i, j;
    for (j = -r; j <= r; j++)
        for (i = -r; i <= r; i++)
            if (filled || i == -r || i == r || j == -r || j == r) plot(c, x + i, y + j, pen);
}

void am_overlay_draw(const am_gpx *g, const am_view *v, int x0, int y0, int w, int h, uint8_t *px, int stride,
                     const am_overlay_pens *pens, int sel_line, int sel_pt)
{
    canvas c;
    int s = AM_ZMAX - v->zoom, i;
    int64_t W = (int64_t)AM_TILE << v->zoom;
    int64_t oy = (int64_t)(v->cy >> s) - v->h / 2;
    int64_t wy0 = (oy + y0 - 4) << s, wy1 = (oy + y0 + h + 4) << s;
    c.px = px; c.stride = stride; c.x0 = x0; c.y0 = y0; c.w = w; c.h = h;
    if (!g->n) return;
    if ((!idx.valid || idx.nlines != g->n) && build(g)) return;
    for (i = 0; i < g->n; i++) {
        const am_line *l = &g->lines[i];
        uint8_t pen = i == sel_line ? pens->sel_line : l->kind == AM_LINE_RTE ? pens->rte : pens->trk;
        int ch;
        if (l->kind == AM_LINE_WPT) continue;
        for (ch = 0; ch * CHUNK < l->n; ch++) {
            int a = ch * CHUNK, b = a + CHUNK < l->n - 1 ? a + CHUNK : l->n - 1, k;
            int32_t x, y;
            if (idx.box[idx.first[i] + ch][1] < wy0 || idx.box[idx.first[i] + ch][0] > wy1) continue;
            am_overlay_screen(v, &l->pts[a].w, &x, &y);
            if (a == b) plot(&c, x, y, pen);
            for (k = a + 1; k <= b; k++) {
                int64_t d = (int64_t)(l->pts[k].w.x >> s) - (l->pts[k - 1].w.x >> s);
                int32_t nx, ny = (int32_t)((l->pts[k].w.y >> s) - oy);
                if (d >= W / 2) d -= W; else if (d < -W / 2) d += W;   /* the short way across 180 degrees */
                nx = (int32_t)(x + d);
                seg(&c, x, y, nx, ny, pen);
                x = nx;
                y = ny;
            }
        }
        if (i == sel_line) {   /* vertices of the selected line, only where they stand apart */
            int32_t lx = 0, ly = 0;
            int any = 0;
            for (ch = 0; ch < l->n; ch++) {
                int32_t x, y;
                am_overlay_screen(v, &l->pts[ch].w, &x, &y);
                if (any && abs(x - lx) < 6 && abs(y - ly) < 6) continue;
                any = 1; lx = x; ly = y;
                if (y >= y0 - 2 && y < y0 + h + 2) box(&c, x, y, 1, pens->outline, 1);
            }
        }
    }
    for (i = 0; i < g->n; i++) {
        const am_line *l = &g->lines[i];
        int k;
        if (l->kind != AM_LINE_WPT) continue;
        for (k = 0; k < l->n; k++) {
            int32_t x, y;
            am_overlay_screen(v, &l->pts[k].w, &x, &y);
            if (y < y0 - 4 || y >= y0 + h + 4) continue;
            box(&c, x, y, 3, pens->outline, 0);
            box(&c, x, y, 2, pens->wpt, 1);
        }
    }
    if (sel_line >= 0 && sel_line < g->n && sel_pt >= 0 && sel_pt < g->lines[sel_line].n) {
        int32_t x, y;
        am_overlay_screen(v, &g->lines[sel_line].pts[sel_pt].w, &x, &y);
        box(&c, x, y, 3, pens->sel, 0);
        box(&c, x, y, 4, pens->sel, 0);
    }
}

int am_overlay_hit(const am_gpx *g, const am_view *v, int sx, int sy, int r, int *line, int *pt)
{
    int i, k, found = 0;
    int64_t best = (int64_t)r * r + 1;
    for (i = 0; i < g->n; i++)
        for (k = 0; k < g->lines[i].n; k++) {
            int32_t x, y;
            int64_t d;
            am_overlay_screen(v, &g->lines[i].pts[k].w, &x, &y);
            d = (int64_t)(x - sx) * (x - sx) + (int64_t)(y - sy) * (y - sy);
            if (d < best || (d == best && g->lines[i].kind == AM_LINE_WPT)) { best = d; *line = i; *pt = k; found = 1; }
        }
    return found;
}
