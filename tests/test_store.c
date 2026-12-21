#include <stdlib.h>
#include "t.h"
#include "core/store.h"

static am_tile_id T(int z, int x, int y) { am_tile_id t; t.z = z; t.x = x; t.y = y; return t; }
static uint8_t out[65536];

static am_store *mk(void)
{
    static am_store st;
    static uint8_t *mem;
    if (!mem) mem = malloc((long)AM_STORE_N * 65536);
    am_store_init(&st, mem);
    return &st;
}

void test_store_lru(void)
{
    am_store *st = mk();
    am_tile_id first = T(10, 0, 0), id;
    int i;
    for (i = 0; i < AM_STORE_N; i++) { id = T(10, i, 0); T_ASSERT(am_store_put(st, &id, NULL, 0) != NULL); }
    for (i = 1; i < AM_STORE_N; i++) { id = T(10, i, 0); T_ASSERT(am_store_get(st, &id) != NULL); }
    id = T(10, 500, 0);
    T_ASSERT(am_store_put(st, &id, NULL, 0) != NULL);
    T_ASSERT(am_store_get(st, &first) == NULL);     /* least recently used went out */
    T_ASSERT(am_store_get(st, &id) != NULL);
}

void test_store_keep(void)
{
    am_store *st = mk();
    am_tile_id keep = T(10, 0, 0), id;
    int i;
    for (i = 0; i < AM_STORE_N; i++) { id = T(10, i, 0); am_store_put(st, &id, NULL, 0); }
    id = T(10, 600, 0);
    am_store_put(st, &id, &keep, 1);
    T_ASSERT(am_store_get(st, &keep) != NULL);
    id = T(10, 1, 0);
    T_ASSERT(am_store_get(st, &id) == NULL);
}

void test_store_compose_exact(void)
{
    am_store *st = mk();
    am_tile_id id = T(12, 5, 5);
    memset(am_store_put(st, &id, NULL, 0), 42, 65536);
    T_EQ_INT(am_store_compose(st, &id, 1, 2, out), AM_COMP_EXACT);
    T_EQ_INT(out[12345], 42);
}

void test_store_compose_parent(void)
{
    am_store *st = mk();
    am_tile_id par = T(11, 2, 3), id = T(12, 5, 7), g = T(13, 11, 15);   /* id: right-bottom quadrant of par */
    uint8_t *p = am_store_put(st, &par, NULL, 0);
    int x, y;
    for (y = 0; y < 256; y++) for (x = 0; x < 256; x++) p[y * 256 + x] = (uint8_t)((x / 16) + (y / 16) * 16);
    T_EQ_INT(am_store_compose(st, &id, 1, 2, out), AM_COMP_PARENT);
    T_EQ_INT(out[0], p[128 * 256 + 128]);
    T_EQ_INT(out[255 * 256 + 255], p[255 * 256 + 255]);
    T_EQ_INT(out[2 * 256 + 2], p[129 * 256 + 129]);
    T_EQ_INT(am_store_compose(st, &g, 1, 2, out), AM_COMP_PARENT);           /* two levels up: 4x */
    T_EQ_INT(out[0], p[(192) * 256 + 192]);
    T_EQ_INT(out[4 * 256 + 4], p[193 * 256 + 193]);
}

void test_store_compose_children(void)
{
    am_store *st = mk();
    am_tile_id id = T(12, 5, 7), c = T(13, 11, 14);    /* top-right child */
    memset(am_store_put(st, &c, NULL, 0), 9, 65536);
    T_EQ_INT(am_store_compose(st, &id, 1, 2, out), AM_COMP_CHILDREN);
    T_EQ_INT(out[0 * 256 + 200], 9);
    T_ASSERT(out[200 * 256 + 0] == 1 || out[200 * 256 + 0] == 2);   /* missing child: checker */
}

void test_store_compose_checker(void)
{
    am_store *st = mk();
    am_tile_id id = T(12, 5, 7);
    T_EQ_INT(am_store_compose(st, &id, 1, 2, out), AM_COMP_CHECKER);
    T_EQ_INT(out[0], 1);
    T_EQ_INT(out[16], 2);
    T_EQ_INT(out[16 * 256], 2);
    T_EQ_INT(out[16 * 256 + 16], 1);
}

void test_store_stale_zoom(void)
{
    am_store *st = mk();
    am_tile_id a = T(11, 5, 7), b = T(12, 5, 7);
    am_store_put(st, &a, NULL, 0);
    T_ASSERT(am_store_get(st, &b) == NULL);
}
