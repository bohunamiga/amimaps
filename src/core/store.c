#include <string.h>
#include "core/store.h"

static int same(const am_tile_id *a, const am_tile_id *b) { return a->x == b->x && a->y == b->y && a->z == b->z; }

void am_store_init(am_store *st, uint8_t *mem)
{
    memset(st, 0, sizeof *st);
    st->mem = mem;
}

static int find(const am_store *st, const am_tile_id *id)
{
    int i;
    for (i = 0; i < AM_STORE_N; i++)
        if (st->s[i].used && same(&st->s[i].id, id)) return i;
    return -1;
}

uint8_t *am_store_get(am_store *st, const am_tile_id *id)
{
    int i = find(st, id);
    if (i < 0) return NULL;
    st->s[i].stamp = ++st->clock;
    return st->mem + (long)i * 65536;
}

static int kept(const am_tile_id *id, const am_tile_id *keep, int nkeep)
{
    int i;
    for (i = 0; i < nkeep; i++) if (same(id, &keep[i])) return 1;
    return 0;
}

uint8_t *am_store_put(am_store *st, const am_tile_id *id, const am_tile_id *keep, int nkeep)
{
    int i = find(st, id), best = -1;
    if (i < 0) {
        for (i = 0; i < AM_STORE_N; i++) {
            if (!st->s[i].used) { best = i; break; }
            if (kept(&st->s[i].id, keep, nkeep)) continue;
            if (best < 0 || st->s[i].stamp < st->s[best].stamp) best = i;
        }
        if (best < 0) best = 0;
        i = best;
        st->s[i].used = 1;
        st->s[i].id = *id;
    }
    st->s[i].stamp = ++st->clock;
    return st->mem + (long)i * 65536;
}

static void checker(uint8_t *out, int x0, int y0, int w, int h, uint8_t a, uint8_t b)
{
    int x, y;
    for (y = y0; y < y0 + h; y++)
        for (x = x0; x < x0 + w; x++)
            out[y * 256 + x] = ((x >> 4) ^ (y >> 4)) & 1 ? b : a;
}

/* Peek without touching LRU order, so stand-ins do not keep stale tiles alive. */
static const uint8_t *peek(const am_store *st, const am_tile_id *id)
{
    int i = find(st, id);
    return i < 0 ? NULL : st->mem + (long)i * 65536;
}

int am_store_compose(am_store *st, const am_tile_id *id, uint8_t grey_a, uint8_t grey_b, uint8_t out[65536])
{
    const uint8_t *src = am_store_get(st, id);
    int k, x, y, q, any = 0;
    if (src) { memcpy(out, src, 65536); return AM_COMP_EXACT; }
    for (k = 1; k <= 3 && k <= id->z; k++) {
        am_tile_id p;
        int ox, oy, size = 256 >> k;
        p.z = id->z - k; p.x = id->x >> k; p.y = id->y >> k;
        src = peek(st, &p);
        if (!src) continue;
        ox = (int)(id->x & ((1 << k) - 1)) * size;
        oy = (int)(id->y & ((1 << k) - 1)) * size;
        for (y = 0; y < 256; y++) {
            const uint8_t *row = src + (oy + (y >> k)) * 256 + ox;
            uint8_t *o = out + y * 256;
            for (x = 0; x < 256; x++) o[x] = row[x >> k];
        }
        return AM_COMP_PARENT;
    }
    if (id->z < AM_ZMAX) {
        for (q = 0; q < 4; q++) {
            am_tile_id c;
            int qx = q & 1, qy = q >> 1;
            c.z = id->z + 1; c.x = id->x * 2 + qx; c.y = id->y * 2 + qy;
            src = peek(st, &c);
            if (!src) { checker(out, qx * 128, qy * 128, 128, 128, grey_a, grey_b); continue; }
            any = 1;
            for (y = 0; y < 128; y++) {
                const uint8_t *row = src + y * 2 * 256;
                uint8_t *o = out + (qy * 128 + y) * 256 + qx * 128;
                for (x = 0; x < 128; x++) o[x] = row[x * 2];
            }
        }
        if (any) return AM_COMP_CHILDREN;
    }
    checker(out, 0, 0, 256, 256, grey_a, grey_b);
    return AM_COMP_CHECKER;
}
