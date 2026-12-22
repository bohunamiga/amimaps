/* Background tile loading: one process, disk cache first, then HTTPS (keep-alive). */
#ifndef AM_FETCHER_H
#define AM_FETCHER_H
#include <exec/ports.h>
#include "core/geo.h"
#include "core/disk.h"
#include "amiga/net.h"
#include "core/search.h"

struct am_tile_msg { struct Message msg; am_tile_id id; int ok; int src; uint32_t ms; uint8_t *map_px; };
/* map_px: 65536 map-palette indices; src: AM_SRC_*; ms: load time; ReplyMsg() when done */

/* Search answer, sent to the same reply port as tiles (tell them apart by mn_Length). n < 0: no network
   or no answer. ReplyMsg() when done; only one is out at a time. */
struct am_search_msg { struct Message msg; int n; char query[128]; am_place places[AM_SEARCH_MAX]; };
void am_fetch_search(const char *query_utf8, double lat, double lon, int zoom);   /* replaces a waiting one */

/* Disk cache: on/off and limit; may be called before am_fetch_start() and at any time after. */
void am_fetch_cache_config(int on, uint32_t limit_bytes);
int  am_fetch_cache_clear(void);        /* waits until the loader has deleted every tile; count */
uint32_t am_fetch_cache_bytes(void);    /* known so far (the drawer is scanned in the background) */
int  am_fetch_cache_scanning(void);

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
/* root NULL: no disk cache. Loads one tile into map[] (disk, then network if c != NULL and net != 0). 0 ok, -1 failed. */
int am_fetch_tile(am_conn *c, const char *root, const am_tile_id *id, int net, uint8_t map[65536], int *src, int *status);
#endif
