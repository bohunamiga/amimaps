#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <exec/memory.h>
#include <devices/timer.h>
#include <intuition/intuition.h>
#include <libraries/gadtools.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/gadtools.h>
#include <proto/graphics.h>
#include "core/version.h"
#include "core/geo.h"
#include "core/view.h"
#include "core/store.h"
#include "core/palette.h"
#include "core/platform.h"
#include "core/queue.h"
#include "amiga/fetcher.h"
#include "amiga/render.h"

unsigned long __stack = 65536;   /* swapped in by libnix (see Makefile) */
static const char version[] __attribute__((used)) = "$VER: AmiMaps " AM_VERSION " (22.12.2026)";

#define VIEW_FILE "ENVARC:AmiMaps.view"
#define IDLE_SECS 1
#define RETRY_SECS 10   /* while visible tiles are missing, ask the loader again this often */

static struct Window *win;
static am_view view;
static am_store store;
static struct MsgPort *tile_port, *timer_port;
static struct timerequest *timer_io;
static int timer_busy;
static uint32_t disk_ms[20];
static int disk_n;

static struct NewMenu menu_def[] = {
    { NM_TITLE, (STRPTR)"Project", 0, 0, 0, 0 },
    { NM_ITEM, (STRPTR)"Quit", (STRPTR)"Q", 0, 0, 0 },
    { NM_TITLE, (STRPTR)"View", 0, 0, 0, 0 },
    { NM_ITEM, (STRPTR)"Zoom in", (STRPTR)"+", 0, 0, 0 },
    { NM_ITEM, (STRPTR)"Zoom out", (STRPTR)"-", 0, 0, 0 },
    { NM_END, 0, 0, 0, 0, 0 }
};

static void view_load(double *lat, double *lon, LONG *zoom)
{
    FILE *f = fopen(VIEW_FILE, "r");
    double a, b;
    int z;
    *lat = 52.2297; *lon = 21.0122; *zoom = 12;
    if (!f) return;
    if (fscanf(f, "%lf %lf %d", &a, &b, &z) == 3 && z >= 0 && z <= AM_ZMAX) { *lat = a; *lon = b; *zoom = z; }
    fclose(f);
}

static void view_save(void)
{
    am_wpt c;
    double lat, lon;
    FILE *f = fopen(VIEW_FILE, "w");
    if (!f) return;
    c.x = view.cx; c.y = view.cy;
    am_world_to_geo(&c, &lat, &lon);
    fprintf(f, "%.6f %.6f %d\n", lat, lon, view.zoom);
    fclose(f);
}

static void show_status(void)
{
    char s[96];
    am_wpt c;
    double lat, lon;
    c.x = view.cx; c.y = view.cy;
    am_world_to_geo(&c, &lat, &lon);
    if (am_fetch_offline())
        snprintf(s, sizeof s, "%.4f %.4f  z=%d  offline", lat, lon, view.zoom);
    else
        snprintf(s, sizeof s, "%.4f %.4f  z=%d  queue=%d", lat, lon, view.zoom, am_fetch_pending());
    am_render_status(s);
}

/* Tiles to load: visible ones from the network, the rest of the 9x9 grid from disk only.
   After IDLE_SECS without movement the ring around the window is fetched from the network too. */
static int32_t want_key[5] = { -1 };

/* Tile range the window covers; the wanted set only changes when this changes. */
static int tiles_moved(void)
{
    int s = AM_ZMAX - view.zoom, i, moved = 0;
    int32_t ox = (view.cx >> s) - view.w / 2, oy = (view.cy >> s) - view.h / 2;
    int32_t k[5];
    k[0] = view.zoom; k[1] = ox >> 8; k[2] = (ox + view.w) >> 8; k[3] = oy >> 8; k[4] = (oy + view.h) >> 8;
    for (i = 0; i < 5; i++) if (k[i] != want_key[i]) { want_key[i] = k[i]; moved = 1; }
    return moved;
}

static void want_tiles(int idle)
{
    am_tile_id near[128], grid[81], ids[256];
    uint8_t flags[256];
    int nn = am_view_wanted(&view, idle ? 1 : 0, near, 128), ng = am_view_grid9(&view, grid), n = 0, i, j;
    for (i = 0; i < nn; i++) {
        if (am_store_get(&store, &near[i])) continue;
        ids[n] = near[i]; flags[n++] = AM_Q_NET;
    }
    for (i = 0; i < ng && n < 256; i++) {
        for (j = 0; j < nn; j++)
            if (near[j].x == grid[i].x && near[j].y == grid[i].y) break;
        if (j < nn || am_store_get(&store, &grid[i])) continue;
        ids[n] = grid[i]; flags[n++] = AM_Q_DISK;
    }
    am_fetch_want(ids, flags, n);
}

static void timer_restart(int secs)
{
    if (timer_busy) { AbortIO((struct IORequest *)timer_io); WaitIO((struct IORequest *)timer_io); }
    timer_io->tr_node.io_Command = TR_ADDREQUEST;
    timer_io->tr_time.tv_secs = secs;
    timer_io->tr_time.tv_micro = 0;
    SendIO((struct IORequest *)timer_io);
    timer_busy = 1;
}

static void view_changed(void)
{
    if (tiles_moved()) want_tiles(0);
    timer_restart(IDLE_SECS);
    show_status();
}

/* Returns the number of tiles received. */
static int take_tiles(void)
{
    struct am_tile_msg *m;
    am_tile_id keep[81];
    int nkeep = -1, got = 0;
    while ((m = (struct am_tile_msg *)GetMsg(tile_port)) != NULL) {
        uint32_t t0 = am_ms();
        uint8_t *slot;
        if (nkeep < 0) nkeep = am_view_grid9(&view, keep);
        slot = am_store_put(&store, &m->id, keep, nkeep);
        am_pal_map_to_pens(m->map_px, am_render_mix, slot);
        if (m->src == AM_SRC_DISK) disk_ms[disk_n++ % 20] = m->ms + (am_ms() - t0);
        am_render_tile_arrived(&view, &store, &m->id);
        ReplyMsg(&m->msg);
        got++;
    }
    return got;
}

static int visible_ready(void)
{
    am_tile_id vis[128];
    int i, n = am_view_wanted(&view, 0, vis, 128);
    for (i = 0; i < n; i++) if (!am_store_get(&store, &vis[i])) return 0;
    return 1;
}

static void pan(int dx, int dy);

static void bench(void)
{
    uint32_t t0 = am_ms(), t1, sum = 0;
    int i, n;
    while (!visible_ready() && am_ms() - t0 < 120000) {
        Wait(1L << tile_port->mp_SigBit | SIGBREAKF_CTRL_C);
        take_tiles();
    }
    { extern uint32_t am_render_t_scroll, am_render_t_fill, am_render_t_put, am_render_t_refresh;
      am_render_t_scroll = am_render_t_fill = am_render_t_put = am_render_t_refresh = 0; }
    t0 = am_ms();
    for (i = 0; i < 200; i++) {
        pan(8, 0);   /* the same path as a mouse drag, tile requests included */
    }
    t1 = am_ms();
    n = disk_n < 20 ? disk_n : 20;
    for (i = 0; i < n; i++) sum += disk_ms[i];
    printf("pan_fps=%lu\n", (unsigned long)(t1 > t0 ? 200000UL / (t1 - t0) : 0));
    printf("disk_tile_ms=%lu (tiles=%d)\n", (unsigned long)(n ? sum / n : 0), n);
    { extern uint32_t am_render_t_scroll, am_render_t_fill, am_render_t_put, am_render_t_refresh;
      printf("total=%lu scroll=%lu refresh=%lu fill=%lu put=%lu\n", (unsigned long)(t1 - t0), (unsigned long)am_render_t_scroll, (unsigned long)am_render_t_refresh, (unsigned long)am_render_t_fill, (unsigned long)am_render_t_put); }
}

static void zoom_at(int dz, int x, int y)
{
    int z = view.zoom + dz;
    if (z < 0 || z > AM_ZMAX) return;
    am_view_zoom_at(&view, z, x, y);
    am_render_all(&view, &store);
    view_changed();
}

/* Moves the view by (dx, dy) screen pixels and scrolls the window by what really moved. */
static void pan(int dx, int dy)
{
    int s = AM_ZMAX - view.zoom;
    int32_t world = (int32_t)AM_TILE << view.zoom;
    int32_t ox = view.cx >> s, oy = view.cy >> s, mx, my;
    am_view_pan(&view, dx, dy);
    mx = ((view.cx >> s) - ox) & (world - 1);
    if (mx >= world / 2) mx -= world;
    my = (view.cy >> s) - oy;
    am_render_scroll(&view, &store, mx, my);
    view_changed();
}

int main(void)
{
    static const char tmpl[] = "LAT/K,LON/K,ZOOM/K/N,OFFLINE/S,BENCH/S";
    LONG args[5] = { 0, 0, 0, 0, 0 };
    struct RDArgs *ra;
    struct Screen *scr = NULL;
    APTR vi = NULL;
    struct Menu *menus = NULL;
    uint8_t *tiles = NULL;
    double lat, lon;
    LONG zoom;
    am_wpt c;
    char root[256];
    int quit = 0, dragging = 0, lastx = 0, lasty = 0, rc = 20;
    ULONG lsecs = 0, lmicros = 0;

    am_ms();   /* opens timer.device before the fetcher process may use it */
    ra = ReadArgs((CONST_STRPTR)tmpl, args, NULL);
    if (!ra) { PrintFault(IoErr(), (CONST_STRPTR)"AmiMaps"); return 10; }
    view_load(&lat, &lon, &zoom);
    if (args[0]) lat = atof((char *)args[0]);
    if (args[1]) lon = atof((char *)args[1]);
    if (args[2]) zoom = *(LONG *)args[2];
    if (zoom < 0) zoom = 0;
    if (zoom > AM_ZMAX) zoom = AM_ZMAX;
    am_geo_to_world(lat, lon, &c);
    view.cx = c.x; view.cy = c.y; view.zoom = (int)zoom;

    tiles = AllocVec((ULONG)AM_STORE_N * 65536, MEMF_ANY);
    tile_port = CreateMsgPort();
    timer_port = CreateMsgPort();
    timer_io = timer_port ? (struct timerequest *)CreateIORequest(timer_port, sizeof *timer_io) : NULL;
    if (!tiles || !tile_port || !timer_io ||
        OpenDevice((CONST_STRPTR)TIMERNAME, UNIT_VBLANK, (struct IORequest *)timer_io, 0) != 0) {
        printf("AmiMaps: not enough memory\n");
        goto out;
    }
    am_store_init(&store, tiles);

    scr = LockPubScreen(NULL);
    if (!scr) goto out;
    win = OpenWindowTags(NULL,
        WA_Title, (ULONG)"AmiMaps " AM_VERSION, WA_PubScreen, (ULONG)scr,
        WA_Left, 0, WA_Top, scr->BarHeight + 1,
        WA_Width, scr->Width > 660 ? 660 : scr->Width,
        WA_Height, scr->Height - scr->BarHeight - 1 > 440 ? 440 : scr->Height - scr->BarHeight - 1,
        WA_SimpleRefresh, TRUE, WA_SizeGadget, TRUE, WA_DragBar, TRUE, WA_DepthGadget, TRUE,
        WA_CloseGadget, TRUE, WA_Activate, TRUE, WA_ReportMouse, TRUE, WA_NewLookMenus, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_NEWSIZE | IDCMP_REFRESHWINDOW | IDCMP_MOUSEBUTTONS |
                  IDCMP_MOUSEMOVE | IDCMP_RAWKEY | IDCMP_VANILLAKEY | IDCMP_MENUPICK,
        TAG_DONE);
    if (!win || am_render_init(win, scr) != 0) { printf("AmiMaps: cannot open the window\n"); goto out; }
    WindowLimits(win, 160 + win->BorderLeft + win->BorderRight,
                 120 + win->BorderTop + win->BorderBottom + scr->RastPort.TxHeight + 4, -1, -1);
    vi = GetVisualInfo(scr, TAG_DONE);
    menus = vi ? CreateMenus(menu_def, TAG_DONE) : NULL;
    if (menus && LayoutMenus(menus, vi, GTMN_NewLookMenus, TRUE, TAG_DONE)) SetMenuStrip(win, menus);

    NameFromLock(GetProgramDir(), (STRPTR)root, sizeof root - 16);
    AddPart((STRPTR)root, (CONST_STRPTR)"Cache", sizeof root);
    if (am_fetch_start(tile_port, root, !args[3]) < 0) { printf("AmiMaps: cannot start the loader\n"); goto out; }

    am_render_resize(&view);
    am_render_all(&view, &store);
    view_changed();

    if (args[4]) { bench(); quit = 2; }
    rc = 0;
    while (!quit) {
        struct IntuiMessage *im;
        int pdx = 0, pdy = 0;
        ULONG sig = Wait(1L << win->UserPort->mp_SigBit | 1L << tile_port->mp_SigBit |
                         1L << timer_port->mp_SigBit | SIGBREAKF_CTRL_C);
        if (sig & SIGBREAKF_CTRL_C) quit = 1;
        if (GetMsg(timer_port)) {
            timer_busy = 0;
            want_tiles(1);
            /* Failed tiles wait out a back-off in the queue; asking again later retries them. */
            if (!am_fetch_offline() && !visible_ready()) timer_restart(RETRY_SECS);
        }
        if (take_tiles()) show_status();
        while ((im = GT_GetIMsg(win->UserPort)) != NULL) {
            ULONG cls = im->Class;
            UWORD code = im->Code;
            int mx = im->MouseX, my = im->MouseY, x, y;
            ULONG secs = im->Seconds, micros = im->Micros;
            GT_ReplyIMsg(im);
            switch (cls) {
            case IDCMP_CLOSEWINDOW: quit = 1; break;
            case IDCMP_NEWSIZE:
                am_render_resize(&view);
                am_render_all(&view, &store);
                view_changed();
                break;
            case IDCMP_REFRESHWINDOW: am_render_refresh(&view, &store); break;
            case IDCMP_MOUSEBUTTONS:
                if (code == SELECTDOWN && am_render_inside(mx, my, &x, &y)) {
                    if (DoubleClick(lsecs, lmicros, secs, micros)) { zoom_at(1, x, y); lsecs = lmicros = 0; break; }
                    lsecs = secs; lmicros = micros;
                    dragging = 1; lastx = mx; lasty = my;
                } else if (code == SELECTUP) dragging = 0;
                break;
            case IDCMP_MOUSEMOVE:
                if (dragging) { pdx += lastx - mx; pdy += lasty - my; lastx = mx; lasty = my; }
                break;
            case IDCMP_RAWKEY:
                if (code == 0x7A || code == 0x7B) {   /* NewMouse wheel up / down */
                    if (!am_render_inside(mx, my, &x, &y)) { x = view.w / 2; y = view.h / 2; }
                    zoom_at(code == 0x7A ? 1 : -1, x, y);
                } else if (code == 0x4C) pdy -= view.h / 4;
                else if (code == 0x4D) pdy += view.h / 4;
                else if (code == 0x4E) pdx += view.w / 4;
                else if (code == 0x4F) pdx -= view.w / 4;
                break;
            case IDCMP_VANILLAKEY:
                if (code == '+' || code == '=') zoom_at(1, view.w / 2, view.h / 2);
                else if (code == '-') zoom_at(-1, view.w / 2, view.h / 2);
                else if (code == 27) quit = 1;
                break;
            case IDCMP_MENUPICK: {
                UWORD sel = code;
                while (sel != MENUNULL) {
                    struct MenuItem *item = ItemAddress(menus, sel);
                    if (MENUNUM(sel) == 0) quit = 1;
                    else if (ITEMNUM(sel) == 0) zoom_at(1, view.w / 2, view.h / 2);
                    else zoom_at(-1, view.w / 2, view.h / 2);
                    sel = item ? item->NextSelect : MENUNULL;
                }
                break;
            }
            }
        }
        if (pdx || pdy) pan(pdx, pdy);   /* one scroll per loop turn, however many moves came in */
    }
    /* The fetcher goes first: libnix stdio keeps one unlocked list of open files, so the main
       process must not fopen() while the fetcher reads or writes tiles. */
    am_fetch_stop();
    if (quit == 1) view_save();   /* BENCH moves the view: not saved */

out:
    am_fetch_stop();
    if (win) {
        ClearMenuStrip(win);
        am_render_free();
        CloseWindow(win);
    }
    if (menus) FreeMenus(menus);
    if (vi) FreeVisualInfo(vi);
    if (scr) UnlockPubScreen(NULL, scr);
    if (timer_io) {
        if (timer_busy) { AbortIO((struct IORequest *)timer_io); WaitIO((struct IORequest *)timer_io); }
        if (timer_io->tr_node.io_Device) CloseDevice((struct IORequest *)timer_io);
        DeleteIORequest((struct IORequest *)timer_io);
    }
    if (timer_port) DeleteMsgPort(timer_port);
    if (tile_port) DeleteMsgPort(tile_port);
    FreeVec(tiles);
    if (ra) FreeArgs(ra);
    return rc;
}
