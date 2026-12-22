#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <exec/semaphores.h>
#include <dos/dostags.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include "amiga/fetcher.h"
#include "amiga/compat.h"
#include "core/png.h"
#include "core/palette.h"
#include "core/queue.h"
#include "core/platform.h"
#include "core/cache.h"

#define HOST "tile.openstreetmap.org"
#define NMSG 2

static uint8_t *lut555;   /* built on the first RGB tile */

int am_fetch_tile(am_conn *c, const char *root, const am_tile_id *id, int net, uint8_t map[65536], int *src, int *status)
{
    am_tile_meta meta;
    am_http_resp resp;
    char path[64];
    uint8_t *body;
    long len;
    int have = root && am_disk_load(root, id, map, &meta) == 0;
    *status = 0;
    if (have && am_tile_fresh(&meta, am_now())) { *src = AM_SRC_DISK; return 0; }
    if (!net || !c) { *src = AM_SRC_STALE; return have ? 0 : -1; }
    snprintf(path, sizeof path, "/%d/%ld/%ld.png", id->z, (long)id->x, (long)id->y);
    if (am_conn_get(c, path, have ? meta.etag : "", &resp, &body, &len) != 0) {
        *src = AM_SRC_STALE;
        return have ? 0 : -1;
    }
    *status = resp.status;
    if (resp.status == 304 && have) {
        if (root) am_disk_touch(root, id, am_now());
        *src = AM_SRC_304;
        return 0;
    }
    if (resp.status == 200) {
        am_png png;
        if (am_png_decode(body, len, &png) == AM_PNG_OK && png.w == 256 && png.h == 256) {
            if (!png.indexed && !lut555 && (lut555 = malloc(32768)) != NULL) am_pal_build_555(lut555);
            if (png.indexed || lut555) {
                am_pal_tile_to_map(&png, lut555, map);
                am_png_free(&png);
                meta.fetched = am_now();
                strncpy(meta.etag, resp.etag, sizeof meta.etag - 1);
                meta.etag[sizeof meta.etag - 1] = 0;
                if (root) am_disk_save(root, id, map, &meta);
                *src = AM_SRC_NET;
                return 0;
            }
            am_png_free(&png);
        }
    }
    *src = AM_SRC_STALE;
    if (have) return am_disk_load(root, id, map, &meta) == 0 ? 0 : -1;  /* map may hold garbage now */
    return -1;
}

/* ---- the fetcher process ---- */

static struct SignalSemaphore qsem;
static am_queue *queue;
static struct MsgPort *main_port;
static struct Task *main_task, *worker;
static char root[128];
static volatile int quit, offline, use_network, start_failed;
static BYTE done_sig = -1;
static char search_path[400], search_query[128];   /* guarded by qsem */
static int search_wanted;
static struct am_search_msg smsg;
static volatile int cache_on = 1, cache_clear_req, cache_cleared, cache_scanning = 1;
static volatile uint32_t cache_limit = AM_CACHE_MB_DEFAULT * 1048576u, cache_bytes;
static am_cache cache;

/* Runs one search in the fetcher process (the only one allowed to use the network). */
static void do_search(struct MsgPort *port, am_conn **sconn)
{
    char path[400];
    am_http_resp resp;
    uint8_t *body;
    long len;
    ObtainSemaphore(&qsem);
    strcpy(path, search_path);
    strcpy(smsg.query, search_query);
    search_wanted = 0;
    ReleaseSemaphore(&qsem);
    smsg.n = -1;
    if (use_network && !offline) {
        if (!*sconn) *sconn = am_conn_open(AM_SEARCH_HOST);
        if (*sconn && am_conn_get(*sconn, path, NULL, &resp, &body, &len) == 0 && resp.status == 200)
            smsg.n = am_search_parse((const char *)body, len, smsg.places, AM_SEARCH_MAX);
    }
    smsg.msg.mn_ReplyPort = port;
    smsg.msg.mn_Length = sizeof smsg;
    smsg.msg.mn_Node.ln_Type = NT_MESSAGE;
    PutMsg(main_port, &smsg.msg);
}

static void worker_main(void)
{
    struct MsgPort *port = CreateMsgPort();
    struct am_tile_msg msgs[NMSG];
    int i, busy = 0, search_out = 0;
    am_conn *conn = NULL, *sconn = NULL;
    memset(msgs, 0, sizeof msgs);
    for (i = 0; i < NMSG && port; i++) {
        msgs[i].msg.mn_ReplyPort = port;
        msgs[i].msg.mn_Length = sizeof msgs[i];
        msgs[i].map_px = malloc(65536);
        if (!msgs[i].map_px) break;
    }
    if (!port || i < NMSG) {
        /* Out of memory: tell am_fetch_start() and leave. done_sig is then signalled only once,
           by the exit path below, so the start-up and exit signals cannot merge into one. */
        start_failed = 1;
        quit = 1;
    } else {
        if (use_network && am_net_init() == 0) conn = am_conn_open(HOST);
        if (!conn) offline = 1;
        Signal(main_task, 1L << done_sig);   /* start-up finished: online or offline */
    }
    am_cache_init(&cache, root, cache_limit);
    while (!quit) {
        am_tile_id id;
        uint8_t flags;
        int got, src, status;
        struct am_tile_msg *m = NULL;
        {
            struct Message *r;
            while ((r = GetMsg(port)) != NULL) { if (r == &smsg.msg) search_out = 0; else busy--; }
        }
        if (cache_clear_req) {
            cache_cleared = am_cache_clear(&cache);
            cache_bytes = 0;
            cache_scanning = 0;
            cache_clear_req = 0;
            Signal(main_task, 1L << done_sig);
            continue;
        }
        if (cache.limit != cache_limit) { cache.limit = cache_limit; am_cache_trim(&cache); cache_bytes = cache.bytes; }
        if (search_wanted && !search_out) { do_search(port, &sconn); search_out = 1; continue; }
        if (busy == NMSG) { Wait(1L << port->mp_SigBit | SIGBREAKF_CTRL_C); continue; }
        for (i = 0; i < NMSG; i++) if (!msgs[i].msg.mn_Node.ln_Type || msgs[i].msg.mn_Node.ln_Type == NT_REPLYMSG) { m = &msgs[i]; break; }
        ObtainSemaphore(&qsem);
        am_queue_tick(queue, am_now());
        got = am_queue_pop(queue, &id, &flags);
        ReleaseSemaphore(&qsem);
        if (!got && cache_on && !cache.scanned) {   /* nothing to load: look at what the drawer holds */
            if (!am_cache_scan_step(&cache)) { am_cache_trim(&cache); cache_scanning = 0; }
            cache_bytes = cache.bytes;
            continue;
        }
        if (!got) { Wait(SIGBREAKF_CTRL_C | SIGBREAKF_CTRL_F | 1L << port->mp_SigBit); continue; }
        if (!m) continue;
        m->id = id;
        m->ms = am_ms();
        m->ok = am_fetch_tile(conn, cache_on ? root : NULL, &id, (flags & AM_Q_NET) && conn, m->map_px, &src, &status) == 0;
        if (m->ok && cache_on && (src == AM_SRC_NET || src == AM_SRC_304)) {
            am_cache_put(&cache, &id, am_now());
            am_cache_trim(&cache);
            cache_bytes = cache.bytes;
        }
        m->ms = am_ms() - m->ms;
        m->src = src;
        ObtainSemaphore(&qsem);
        am_queue_done(queue, &id, m->ok || !(flags & AM_Q_NET));
        ReleaseSemaphore(&qsem);
        if (m->ok) {
            m->msg.mn_Node.ln_Type = NT_MESSAGE;
            PutMsg(main_port, &m->msg);
            busy++;
        }
    }
    while (busy > 0 || search_out) {
        struct Message *r;
        WaitPort(port);
        while ((r = GetMsg(port)) != NULL) { if (r == &smsg.msg) search_out = 0; else busy--; }
    }
    am_conn_close(sconn);
    am_cache_free(&cache);
    for (i = 0; i < NMSG; i++) free(msgs[i].map_px);
    am_conn_close(conn);
    am_net_cleanup();
    if (port) DeleteMsgPort(port);
    Forbid();
    Signal(main_task, 1L << done_sig);
}

int am_fetch_start(struct MsgPort *reply_port, const char *cache_root, int use_net)
{
    use_network = use_net;
    InitSemaphore(&qsem);
    queue = am_queue_new();
    main_port = reply_port;
    main_task = FindTask(NULL);
    strncpy(root, cache_root, sizeof root - 1);
    am_mkdir(root);
    done_sig = AllocSignal(-1);
    quit = 0;
    if (!queue || done_sig < 0) return -1;
    worker = (struct Task *)CreateNewProcTags(NP_Entry, AM_TAG(worker_main), NP_Name, AM_TAG("AmiMaps fetcher"),
                                               NP_StackSize, AM_64BIT ? 262144 : 131072, NP_Priority, -1, TAG_DONE);
    if (!worker) return -1;
    Wait(1L << done_sig);
    if (start_failed) { worker = NULL; return -1; }   /* the worker has already exited */
    return offline ? 1 : 0;
}

void am_fetch_want(const am_tile_id *ids, const uint8_t *flags, int n)
{
    ObtainSemaphore(&qsem);
    am_queue_set(queue, ids, flags, n);
    ReleaseSemaphore(&qsem);
    if (worker) Signal(worker, SIGBREAKF_CTRL_F);
}

int am_fetch_offline(void) { return offline; }

void am_fetch_cache_config(int on, uint32_t limit_bytes)
{
    cache_on = on;
    cache_limit = limit_bytes;
    if (!on) cache_scanning = 0;
    if (worker) Signal(worker, SIGBREAKF_CTRL_F);
}

int am_fetch_cache_clear(void)
{
    if (!worker) return 0;
    SetSignal(0, 1L << done_sig);
    cache_clear_req = 1;
    Signal(worker, SIGBREAKF_CTRL_F);
    while (cache_clear_req) Wait(1L << done_sig);
    return cache_cleared;
}

uint32_t am_fetch_cache_bytes(void) { return cache_bytes; }
int am_fetch_cache_scanning(void) { return cache_on && cache_scanning; }

void am_fetch_search(const char *query_utf8, double lat, double lon, int zoom)
{
    if (!worker) return;
    ObtainSemaphore(&qsem);
    if (am_search_path(search_path, sizeof search_path, query_utf8, lat, lon, zoom) > 0) {
        strncpy(search_query, query_utf8, sizeof search_query - 1);
        search_query[sizeof search_query - 1] = 0;
        search_wanted = 1;
    }
    ReleaseSemaphore(&qsem);
    Signal(worker, SIGBREAKF_CTRL_F);
}

int am_fetch_pending(void)
{
    int n;
    if (!queue) return 0;
    ObtainSemaphore(&qsem);
    n = am_queue_count(queue);
    ReleaseSemaphore(&qsem);
    return n;
}

void am_fetch_stop(void)
{
    if (worker) {
        quit = 1;
        Signal(worker, SIGBREAKF_CTRL_C);
        /* The worker waits for every tile message it sent to come back before it exits.
           Tiles that arrived after the main loop stopped reading are replied here, unused. */
        for (;;) {
            ULONG sig = Wait(1L << done_sig | 1L << main_port->mp_SigBit);
            struct Message *m;
            while ((m = GetMsg(main_port)) != NULL) ReplyMsg(m);
            if (sig & 1L << done_sig) break;
        }
        worker = NULL;
    }
    if (done_sig >= 0) FreeSignal(done_sig);   /* safe to call twice */
    done_sig = -1;
    am_queue_free(queue);
    queue = NULL;
}
