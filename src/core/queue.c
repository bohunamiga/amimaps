#include <stdlib.h>
#include <string.h>
#include "core/queue.h"

#define QMAX 256
#define FLIGHT 8
#define BACKOFF 64

typedef struct { am_tile_id id; uint32_t until; uint16_t delay; } am_fail;

struct am_queue {
    am_tile_id ids[QMAX];
    uint8_t flags[QMAX];
    int n, next;
    am_tile_id flight[FLIGHT];
    int nflight;
    am_fail fail[BACKOFF];
    int nfail;
    uint32_t now;
};

static int same(const am_tile_id *a, const am_tile_id *b) { return a->x == b->x && a->y == b->y && a->z == b->z; }

am_queue *am_queue_new(void) { return calloc(1, sizeof(am_queue)); }
void am_queue_free(am_queue *q) { free(q); }
void am_queue_tick(am_queue *q, uint32_t now) { q->now = now; }

void am_queue_set(am_queue *q, const am_tile_id *ids, const uint8_t *flags, int n)
{
    if (n > QMAX) n = QMAX;
    memcpy(q->ids, ids, n * sizeof *ids);
    memcpy(q->flags, flags, n);
    q->n = n;
    q->next = 0;
}

static int blocked(const am_queue *q, const am_tile_id *id)
{
    int i;
    for (i = 0; i < q->nflight; i++) if (same(&q->flight[i], id)) return 1;
    for (i = 0; i < q->nfail; i++) if (same(&q->fail[i].id, id)) return q->now < q->fail[i].until;
    return 0;
}

int am_queue_pop(am_queue *q, am_tile_id *id, uint8_t *flags)
{
    int i;
    if (q->nflight >= FLIGHT) return 0;
    for (i = q->next; i < q->n; i++) {
        if (blocked(q, &q->ids[i])) continue;
        *id = q->ids[i];
        *flags = q->flags[i];
        q->flight[q->nflight++] = *id;
        /* drop the entry so a later pop does not hand it out again */
        memmove(q->ids + i, q->ids + i + 1, (q->n - i - 1) * sizeof *q->ids);
        memmove(q->flags + i, q->flags + i + 1, q->n - i - 1);
        q->n--;
        return 1;
    }
    return 0;
}

void am_queue_done(am_queue *q, const am_tile_id *id, int ok)
{
    int i;
    for (i = 0; i < q->nflight; i++)
        if (same(&q->flight[i], id)) { q->flight[i] = q->flight[--q->nflight]; break; }
    for (i = 0; i < q->nfail; i++)
        if (same(&q->fail[i].id, id)) break;
    if (ok) {
        if (i < q->nfail) q->fail[i] = q->fail[--q->nfail];
        return;
    }
    if (i == q->nfail) {
        if (q->nfail < BACKOFF) q->nfail++;
        else i = 0;                         /* full: reuse the oldest slot */
        q->fail[i].id = *id;
        q->fail[i].delay = 30;
    } else {
        q->fail[i].delay = q->fail[i].delay >= 300 ? 600 : q->fail[i].delay * 2;
    }
    q->fail[i].until = q->now + q->fail[i].delay;
}

int am_queue_count(const am_queue *q)
{
    int i, n = q->nflight;
    for (i = 0; i < q->n; i++) if (!blocked(q, &q->ids[i])) n++;
    return n;
}
