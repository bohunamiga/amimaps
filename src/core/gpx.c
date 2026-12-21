#include <stdlib.h>
#include <string.h>
#include "core/gpx.h"

void am_gpx_init(am_gpx *g)
{
    memset(g, 0, sizeof *g);
}

void am_gpx_free(am_gpx *g)
{
    int i;
    for (i = 0; i < g->n; i++) free(g->lines[i].pts);
    free(g->lines);
    free(g->pool);
    am_gpx_init(g);
}

uint32_t am_gpx_str(am_gpx *g, const char *s, int n)
{
    uint32_t off;
    if (n < 0) n = (int)strlen(s);
    if (n == 0) return 0;
    if (g->pool_n == 0) g->pool_n = 1;             /* offset 0 means "none" */
    if (g->pool_n + (uint32_t)n + 1 > g->pool_cap) {
        uint32_t cap = g->pool_cap ? g->pool_cap : 4096;
        char *p;
        while (g->pool_n + (uint32_t)n + 1 > cap) cap *= 2;
        p = realloc(g->pool, cap);
        if (!p) return 0;
        if (!g->pool) p[0] = 0;
        g->pool = p;
        g->pool_cap = cap;
    }
    off = g->pool_n;
    memcpy(g->pool + off, s, n);
    g->pool[off + n] = 0;
    g->pool_n += (uint32_t)n + 1;
    return off;
}

const char *am_gpx_s(const am_gpx *g, uint32_t off)
{
    return off && g->pool ? g->pool + off : "";
}

static int lines_grow(am_gpx *g)
{
    if (g->n == g->cap) {
        int cap = g->cap ? g->cap * 2 : 8;
        am_line *l = realloc(g->lines, cap * sizeof *l);
        if (!l) return -1;
        g->lines = l;
        g->cap = cap;
    }
    return 0;
}

int am_gpx_line_new(am_gpx *g, int kind, int group)
{
    am_line *l;
    if (lines_grow(g)) return -1;
    l = &g->lines[g->n];
    memset(l, 0, sizeof *l);
    l->kind = kind;
    l->group = group;
    return g->n++;
}

int am_gpx_line_insert(am_gpx *g, int at, const am_line *l)
{
    if (lines_grow(g)) return -1;
    memmove(&g->lines[at + 1], &g->lines[at], (g->n - at) * sizeof *l);
    g->lines[at] = *l;
    g->n++;
    return 0;
}

void am_gpx_line_remove(am_gpx *g, int line)
{
    free(g->lines[line].pts);
    memmove(&g->lines[line], &g->lines[line + 1], (g->n - line - 1) * sizeof *g->lines);
    g->n--;
}

int am_gpx_pts_replace(am_gpx *g, int line, int at, int del, const am_pt *ins, int nins)
{
    am_line *l = &g->lines[line];
    int n = l->n - del + nins;
    if (n > l->cap) {
        int cap = l->cap ? l->cap : 16;
        am_pt *p;
        while (cap < n) cap *= 2;
        p = realloc(l->pts, cap * sizeof *p);
        if (!p) return -1;
        l->pts = p;
        l->cap = cap;
    }
    memmove(&l->pts[at + nins], &l->pts[at + del], (l->n - at - del) * sizeof *l->pts);
    if (nins) memcpy(&l->pts[at], ins, nins * sizeof *ins);
    l->n = n;
    return 0;
}

void am_gpx_pt_set(am_pt *p, double lat, double lon)
{
    p->lat = lat;
    p->lon = lon;
    am_geo_to_world(lat, lon, &p->w);
}

int am_gpx_count(const am_gpx *g)
{
    int i, n = 0;
    for (i = 0; i < g->n; i++) n += g->lines[i].n;
    return n;
}

int am_gpx_wpt_line(am_gpx *g, int create)
{
    int i;
    for (i = 0; i < g->n; i++) if (g->lines[i].kind == AM_LINE_WPT) return i;
    return create ? am_gpx_line_new(g, AM_LINE_WPT, -1) : -1;
}
