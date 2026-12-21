#include "t.h"
#include "core/queue.h"

static am_tile_id T(int z, int x, int y) { am_tile_id t; t.z = z; t.x = x; t.y = y; return t; }

void test_queue_order(void)
{
    am_queue *q = am_queue_new();
    am_tile_id ids[3] = { T(5, 1, 1), T(5, 2, 1), T(5, 3, 1) }, got;
    uint8_t fl[3] = { AM_Q_NET, AM_Q_NET, AM_Q_DISK }, f;
    am_queue_set(q, ids, fl, 3);
    T_EQ_INT(am_queue_pop(q, &got, &f), 1); T_EQ_INT(got.x, 1); T_EQ_INT(f, AM_Q_NET);
    T_EQ_INT(am_queue_pop(q, &got, &f), 1); T_EQ_INT(got.x, 2);
    T_EQ_INT(am_queue_pop(q, &got, &f), 1); T_EQ_INT(got.x, 3); T_EQ_INT(f, AM_Q_DISK);
    T_EQ_INT(am_queue_pop(q, &got, &f), 0);
    am_queue_free(q);
}

void test_queue_replace(void)
{
    am_queue *q = am_queue_new();
    am_tile_id a[2] = { T(5, 1, 1), T(5, 2, 1) }, b[1] = { T(6, 2, 2) }, got;
    uint8_t fl[2] = { AM_Q_NET, AM_Q_NET }, f;
    am_queue_set(q, a, fl, 2);
    am_queue_set(q, b, fl, 1);
    T_EQ_INT(am_queue_pop(q, &got, &f), 1);
    T_EQ_INT(got.z, 6);
    T_EQ_INT(am_queue_pop(q, &got, &f), 0);
    am_queue_free(q);
}

void test_queue_in_flight(void)
{
    am_queue *q = am_queue_new();
    am_tile_id a[2] = { T(5, 1, 1), T(5, 2, 1) }, got;
    uint8_t fl[2] = { AM_Q_NET, AM_Q_NET }, f;
    am_queue_set(q, a, fl, 2);
    T_EQ_INT(am_queue_pop(q, &got, &f), 1);        /* 5/1/1 now in flight */
    am_queue_set(q, a, fl, 2);                      /* view changed but still wants both */
    T_EQ_INT(am_queue_pop(q, &got, &f), 1);
    T_EQ_INT(got.x, 2);
    T_EQ_INT(am_queue_pop(q, &got, &f), 0);
    am_queue_done(q, &a[0], 1);
    am_queue_set(q, a, fl, 1);
    T_EQ_INT(am_queue_pop(q, &got, &f), 1);        /* done: may be asked again */
    am_queue_free(q);
}

void test_queue_backoff(void)
{
    am_queue *q = am_queue_new();
    am_tile_id a[1] = { T(5, 1, 1) }, got;
    uint8_t fl[1] = { AM_Q_NET }, f;
    am_queue_tick(q, 1000);
    am_queue_set(q, a, fl, 1);
    T_EQ_INT(am_queue_pop(q, &got, &f), 1);
    am_queue_done(q, &a[0], 0);
    am_queue_set(q, a, fl, 1);
    T_EQ_INT(am_queue_pop(q, &got, &f), 0);
    am_queue_tick(q, 1029);
    T_EQ_INT(am_queue_pop(q, &got, &f), 0);
    am_queue_tick(q, 1030);
    T_EQ_INT(am_queue_pop(q, &got, &f), 1);
    am_queue_done(q, &a[0], 0);                     /* second failure: 60 s */
    am_queue_set(q, a, fl, 1);
    am_queue_tick(q, 1089);
    T_EQ_INT(am_queue_pop(q, &got, &f), 0);
    am_queue_tick(q, 1090);
    T_EQ_INT(am_queue_pop(q, &got, &f), 1);
    am_queue_free(q);
}

void test_queue_count(void)
{
    am_queue *q = am_queue_new();
    am_tile_id a[3] = { T(5, 1, 1), T(5, 2, 1), T(5, 3, 1) }, got;
    uint8_t fl[3] = { AM_Q_NET, AM_Q_NET, AM_Q_NET }, f;
    am_queue_tick(q, 1000);
    am_queue_set(q, a, fl, 3);
    T_EQ_INT(am_queue_count(q), 3);
    am_queue_pop(q, &got, &f);
    T_EQ_INT(am_queue_count(q), 3);          /* in flight still counts */
    am_queue_done(q, &got, 0);               /* failed: backed off, no longer pending */
    am_queue_set(q, a, fl, 3);
    T_EQ_INT(am_queue_count(q), 2);
    am_queue_free(q);
}
