/* Tile request queue: replaced on every view change, skips tiles in flight, backs off failures. No locking. */
#ifndef AM_QUEUE_H
#define AM_QUEUE_H
#include <stdint.h>
#include "core/geo.h"

#define AM_Q_DISK 1   /* disk only */
#define AM_Q_NET  2   /* disk, then network */

typedef struct am_queue am_queue;
am_queue *am_queue_new(void);
void am_queue_free(am_queue *q);
void am_queue_set(am_queue *q, const am_tile_id *ids, const uint8_t *flags, int n); /* order = priority, max 256 */
int  am_queue_pop(am_queue *q, am_tile_id *id, uint8_t *flags);                       /* 1 if got one */
void am_queue_done(am_queue *q, const am_tile_id *id, int ok);  /* ok=0: blocked 30, 60, 120 ... 600 s */
void am_queue_tick(am_queue *q, uint32_t now);
int  am_queue_count(const am_queue *q);  /* waiting (not backed off) + in flight, for the status bar */
#endif
