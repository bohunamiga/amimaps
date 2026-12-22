/* FetchTest Z X Y [HOST] - HOST overrides the tile server (an unknown name simulates no network).
   Loads one tile into PROGDIR:Cache and prints where it came from and how long it took. */
#include <stdio.h>
#include <stdlib.h>
#include <proto/exec.h>
#include "amiga/fetcher.h"
#include "core/platform.h"

#if defined(__mc68000__) || defined(__m68k__)
unsigned long __stack = 131072;   /* swapped in by libnix (see Makefile): a TLS handshake overflows the 4 KB CLI default */
#endif

int main(int argc, char **argv)
{
    static uint8_t map[65536];
    am_tile_id id;
    am_conn *c = NULL;
    uint32_t t0, t1;
    int src, status, rc;
    static const char *names[] = { "disk", "network", "304 not modified", "stale disk copy" };
    if (argc != 4 && argc != 5) { printf("Usage: FetchTest Z X Y [HOST]\n"); return 5; }
    id.z = atoi(argv[1]); id.x = atol(argv[2]); id.y = atol(argv[3]);
    setvbuf(stdout, NULL, _IONBF, 0);
    am_ms();
    t0 = am_ms();
    if (am_net_init() == 0) c = am_conn_open(argc == 5 ? argv[4] : "tile.openstreetmap.org");
    t1 = am_ms();
    printf("network: %s (%lu ms)\n", c ? "ready" : "offline", (unsigned long)(t1 - t0));
    t0 = am_ms();
    rc = am_fetch_tile(c, "PROGDIR:Cache", &id, 1, map, &src, &status);
    t1 = am_ms();
    if (rc == 0) printf("tile %d/%ld/%ld: %s, HTTP %d, %lu ms\n", id.z, (long)id.x, (long)id.y, names[src], status, (unsigned long)(t1 - t0));
    else printf("tile %d/%ld/%ld: failed, HTTP %d, %lu ms\n", id.z, (long)id.x, (long)id.y, status, (unsigned long)(t1 - t0));
    if (c) {   /* second tile on the same connection: keep-alive cost */
        id.x++;
        t0 = am_ms();
        rc = am_fetch_tile(c, "PROGDIR:Cache", &id, 1, map, &src, &status);
        t1 = am_ms();
        printf("tile %d/%ld/%ld: %s, HTTP %d, %lu ms\n", id.z, (long)id.x, (long)id.y, rc == 0 ? names[src] : "failed", status, (unsigned long)(t1 - t0));
    }
    am_conn_close(c);
    am_net_cleanup();
    return rc == 0 ? 0 : 10;
}
