#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/cache.h"
#include "core/platform.h"

typedef struct { char name[32]; int dir; uint32_t mtime; } entry;
typedef struct { entry *e; int n, cap; } listing;

static void collect(void *ctx, const char *name, int is_dir, uint32_t mtime)
{
    listing *l = ctx;
    if (strlen(name) >= sizeof l->e->name) return;
    if (l->n == l->cap) {
        int cap = l->cap ? l->cap * 2 : 64;
        entry *e = realloc(l->e, cap * sizeof *e);
        if (!e) return;
        l->e = e;
        l->cap = cap;
    }
    strcpy(l->e[l->n].name, name);
    l->e[l->n].dir = is_dir;
    l->e[l->n].mtime = mtime;
    l->n++;
}

static int list(const char *path, listing *l)
{
    l->e = NULL;
    l->n = l->cap = 0;
    return am_dir_list(path, collect, l);
}

/* "123" or "123.amt": the number; -1 otherwise */
static long number(const char *s, int file)
{
    long v = 0;
    const char *p = s;
    if (*p < '0' || *p > '9') return -1;
    while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
    if (file ? strcmp(p, ".amt") : *p) return -1;
    return v;
}

/* Numbered drawers of path into a new array; count. */
static int drawers(const char *path, int32_t **out)
{
    listing l;
    int i, n = 0;
    *out = NULL;
    if (list(path, &l) != 0 || !l.n) { free(l.e); return 0; }
    *out = malloc(l.n * sizeof **out);
    for (i = 0; *out && i < l.n; i++) {
        long v = l.e[i].dir ? number(l.e[i].name, 0) : -1;
        if (v >= 0) (*out)[n++] = (int32_t)v;
    }
    free(l.e);
    return n;
}

static void add(am_cache *c, int z, int32_t x, int32_t y, uint32_t stamp)
{
    if (c->n == c->cap) {
        int cap = c->cap ? c->cap * 2 : 256;
        am_cache_ent *e = realloc(c->e, cap * sizeof *e);
        if (!e) return;
        c->e = e;
        c->cap = cap;
    }
    c->e[c->n].z = (int8_t)z;
    c->e[c->n].x = x;
    c->e[c->n].y = y;
    c->e[c->n].stamp = stamp;
    c->n++;
    c->bytes += AM_CACHE_TILE_BYTES;
}

void am_cache_init(am_cache *c, const char *root, uint32_t limit_bytes)
{
    memset(c, 0, sizeof *c);
    strncpy(c->root, root, sizeof c->root - 1);
    c->limit = limit_bytes;
}

static void scan_done(am_cache *c);

void am_cache_free(am_cache *c)
{
    free(c->e);
    free(c->zs);
    free(c->xs);
    memset(c, 0, sizeof *c);
}

static int by_id(const void *a, const void *b)
{
    const am_cache_ent *p = a, *q = b;
    if (p->z != q->z) return p->z - q->z;
    if (p->x != q->x) return p->x < q->x ? -1 : 1;
    if (p->y != q->y) return p->y < q->y ? -1 : 1;
    return p->stamp > q->stamp ? -1 : p->stamp < q->stamp;   /* newest first */
}

/* Tiles put while the scan ran may also have been found by it: keep one, the newest. */
static void scan_done(am_cache *c)
{
    int i, n = 0;
    if (c->n) qsort(c->e, c->n, sizeof *c->e, by_id);
    for (i = 0; i < c->n; i++)
        if (!n || c->e[i].z != c->e[n - 1].z || c->e[i].x != c->e[n - 1].x || c->e[i].y != c->e[n - 1].y)
            c->e[n++] = c->e[i];
    c->n = n;
    c->bytes = (uint32_t)n * AM_CACHE_TILE_BYTES;
    free(c->zs);
    free(c->xs);
    c->zs = c->xs = NULL;
    c->scanned = 1;
}

int am_cache_scan_step(am_cache *c)
{
    char path[320];
    if (c->scanned) return 0;
    if (!c->started) {
        c->started = 1;
        c->nz = drawers(c->root, &c->zs);
        return 1;
    }
    if (c->ix < c->nx) {   /* the tiles of one x drawer */
        listing l;
        int i;
        snprintf(path, sizeof path, "%s/%d/%ld", c->root, c->cur_z, (long)c->xs[c->ix]);
        if (list(path, &l) == 0)
            for (i = 0; i < l.n; i++) {
                long y = l.e[i].dir ? -1 : number(l.e[i].name, 1);
                if (y >= 0) add(c, c->cur_z, c->xs[c->ix], (int32_t)y, l.e[i].mtime);
            }
        free(l.e);
        c->ix++;
        return 1;
    }
    if (c->iz < c->nz) {   /* the x drawers of the next zoom */
        c->cur_z = c->zs[c->iz++];
        free(c->xs);
        snprintf(path, sizeof path, "%s/%d", c->root, c->cur_z);
        c->nx = drawers(path, &c->xs);
        c->ix = 0;
        return 1;
    }
    scan_done(c);
    return 0;
}

void am_cache_put(am_cache *c, const am_tile_id *id, uint32_t stamp)
{
    int i;
    if (c->scanned)
        for (i = 0; i < c->n; i++)
            if (c->e[i].y == id->y && c->e[i].x == id->x && c->e[i].z == id->z) { c->e[i].stamp = stamp; return; }
    add(c, id->z, id->x, id->y, stamp);
}

static int by_age(const void *a, const void *b)
{
    const am_cache_ent *p = a, *q = b;
    return p->stamp < q->stamp ? -1 : p->stamp > q->stamp;
}

int am_cache_trim(am_cache *c)
{
    char path[320];
    uint32_t goal = c->limit / 10 * 9;
    int k = 0;
    if (c->bytes <= c->limit) return 0;
    qsort(c->e, c->n, sizeof *c->e, by_age);
    while (k < c->n && c->bytes > goal) {
        snprintf(path, sizeof path, "%s/%d/%ld/%ld.amt", c->root, c->e[k].z, (long)c->e[k].x, (long)c->e[k].y);
        am_fremove(path);
        c->bytes -= AM_CACHE_TILE_BYTES;
        k++;
    }
    memmove(c->e, c->e + k, (c->n - k) * sizeof *c->e);
    c->n -= k;
    return k;
}

int am_cache_clear(am_cache *c)
{
    char path[320];
    int32_t *zs, *xs;
    int nz = drawers(c->root, &zs), iz, ix, i, count = 0;
    for (iz = 0; iz < nz; iz++) {
        int nx;
        snprintf(path, sizeof path, "%s/%ld", c->root, (long)zs[iz]);
        nx = drawers(path, &xs);
        for (ix = 0; ix < nx; ix++) {
            listing l;
            snprintf(path, sizeof path, "%s/%ld/%ld", c->root, (long)zs[iz], (long)xs[ix]);
            if (list(path, &l) == 0)
                for (i = 0; i < l.n; i++) {
                    char f[360];
                    if (l.e[i].dir) continue;
                    snprintf(f, sizeof f, "%s/%s", path, l.e[i].name);
                    if (am_fremove(f) == 0 && number(l.e[i].name, 1) >= 0) count++;
                }
            free(l.e);
            am_fremove(path);
        }
        free(xs);
        snprintf(path, sizeof path, "%s/%ld", c->root, (long)zs[iz]);
        am_fremove(path);
    }
    free(zs);
    free(c->zs);
    free(c->xs);
    c->zs = c->xs = NULL;
    c->n = 0;
    c->bytes = 0;
    c->scanned = 1;
    return count;
}
