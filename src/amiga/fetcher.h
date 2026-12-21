/* Background tile loading: one process, disk cache first, then HTTPS (keep-alive). */
#ifndef AM_FETCHER_H
#define AM_FETCHER_H
#include <exec/ports.h>
#include "core/geo.h"
#include "core/disk.h"
#include "amiga/net.h"

struct am_tile_msg { struct Message msg; am_tile_id id; int ok; int src; uint32_t ms; uint8_t *map_px; };
/* map_px: 65536 map-palette indices; src: AM_SRC_*; ms: load time; ReplyMsg() when done */

int  am_fetch_start(struct MsgPort *reply_port, const char *cache_root, int use_net);
     /* 0 ok, 1 offline (use_net == 0 or no network: disk only), -1 error */
void am_fetch_want(const am_tile_id *ids, const uint8_t *flags, int n); /* replaces the queue */
int  am_fetch_offline(void);
int  am_fetch_pending(void);   /* tiles waiting or loading */
void am_fetch_stop(void);

#define AM_SRC_DISK    0   /* fresh tile from disk */
#define AM_SRC_NET     1   /* downloaded */
#define AM_SRC_304     2   /* revalidated, disk copy kept */
#define AM_SRC_STALE   3   /* old disk copy, network failed */
/* Loads one tile into map[] (disk, then network if c != NULL and net != 0). 0 ok, -1 failed. */
int am_fetch_tile(am_conn *c, const char *root, const am_tile_id *id, int net, uint8_t map[65536], int *src, int *status);
#endif
