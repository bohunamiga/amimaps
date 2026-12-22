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
#include <workbench/startup.h>
#include <devices/inputevent.h>
#include "core/version.h"
#include "core/geo.h"
#include "core/view.h"
#include "core/store.h"
#include "core/palette.h"
#include "core/platform.h"
#include "core/queue.h"
#include "amiga/fetcher.h"
#include "amiga/render.h"
#include "amiga/ui.h"
#include "core/doc.h"
#include "core/overlay.h"
#include "core/tools.h"
#include "core/track.h"
#include "core/text.h"
#include "amiga/profile.h"
#include "amiga/strings.h"
#include "amiga/searchwin.h"
#include "core/search.h"
#include "amiga/compat.h"
#include "core/cache.h"

#if defined(__mc68000__) || defined(__m68k__)
unsigned long __stack = 65536;   /* swapped in by libnix (see Makefile) */
#endif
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

enum { M_OPEN = 1, M_SAVE, M_SAVEAS, M_QUIT, M_UNDO, M_REDO, M_DELETE, M_SPLIT, M_JOIN, M_WPT,
       M_ZIN, M_ZOUT, M_FIT, M_SEARCH, M_FILL, M_PROFILE, M_STATS, M_SIMPLIFY, M_SMOOTH, M_SETTINGS, M_CACHE, M_CACHE_CLEAR,
       M_MODE /* + mode */ };
#define MODE_MENU 4   /* menu number of "Mode" */
#define PREFS_FILE "ENVARC:AmiMaps.prefs"
enum { MODE_PAN, MODE_SELECT, MODE_APPEND, MODE_NEWTRK, MODE_NEWRTE, MODE_WPT, MODE_MEASURE, NMODES };
static const int mode_names[NMODES] = { MSG_ST_PAN, MSG_ST_SELECT, MSG_ST_APPEND, MSG_ST_NEWTRK, MSG_ST_NEWRTE, MSG_ST_WPT, MSG_ST_MEASURE };

#define L(id) ((STRPTR)(ULONG)(id + 1))   /* catalog id, replaced by the text at start (0 = no label) */
#define MX(k) (0x7F & ~(1 << (k)))
static struct NewMenu menu_def[] = {
    { NM_TITLE, L(MSG_PROJECT), 0, 0, 0, 0 },
    { NM_ITEM, L(MSG_OPEN), (STRPTR)"O", 0, 0, (APTR)M_OPEN },
    { NM_ITEM, L(MSG_SAVE), (STRPTR)"S", 0, 0, (APTR)M_SAVE },
    { NM_ITEM, L(MSG_SAVEAS), (STRPTR)"A", 0, 0, (APTR)M_SAVEAS },
    { NM_ITEM, NM_BARLABEL, 0, 0, 0, 0 },
    { NM_ITEM, L(MSG_QUIT), (STRPTR)"Q", 0, 0, (APTR)M_QUIT },
    { NM_TITLE, L(MSG_EDIT), 0, 0, 0, 0 },
    { NM_ITEM, L(MSG_UNDO), (STRPTR)"Z", 0, 0, (APTR)M_UNDO },
    { NM_ITEM, L(MSG_REDO), (STRPTR)"Y", 0, 0, (APTR)M_REDO },
    { NM_ITEM, L(MSG_DELETE), 0, 0, 0, (APTR)M_DELETE },
    { NM_ITEM, L(MSG_SPLIT), 0, 0, 0, (APTR)M_SPLIT },
    { NM_ITEM, L(MSG_JOIN), 0, 0, 0, (APTR)M_JOIN },
    { NM_ITEM, L(MSG_WPTNAME), (STRPTR)"N", 0, 0, (APTR)M_WPT },
    { NM_TITLE, L(MSG_VIEW), 0, 0, 0, 0 },
    { NM_ITEM, L(MSG_ZIN), (STRPTR)"+", 0, 0, (APTR)M_ZIN },
    { NM_ITEM, L(MSG_ZOUT), (STRPTR)"-", 0, 0, (APTR)M_ZOUT },
    { NM_ITEM, L(MSG_FIT), (STRPTR)"W", 0, 0, (APTR)M_FIT },
    { NM_ITEM, L(MSG_SEARCH), (STRPTR)"F", 0, 0, (APTR)M_SEARCH },
    { NM_TITLE, L(MSG_TOOLS), 0, 0, 0, 0 },
    { NM_ITEM, L(MSG_FILL), (STRPTR)"E", 0, 0, (APTR)M_FILL },
    { NM_ITEM, L(MSG_PROFILE), (STRPTR)"P", 0, 0, (APTR)M_PROFILE },
    { NM_ITEM, L(MSG_STATS), (STRPTR)"I", 0, 0, (APTR)M_STATS },
    { NM_ITEM, L(MSG_SIMPLIFY), 0, 0, 0, (APTR)M_SIMPLIFY },
    { NM_ITEM, L(MSG_SMOOTH), 0, 0, 0, (APTR)M_SMOOTH },
    { NM_ITEM, NM_BARLABEL, 0, 0, 0, 0 },
    { NM_ITEM, L(MSG_SETTINGS), 0, 0, 0, (APTR)M_SETTINGS },
    { NM_ITEM, L(MSG_CACHE_MENU), 0, 0, 0, (APTR)M_CACHE },
    { NM_ITEM, L(MSG_CACHE_CLEAR), 0, 0, 0, (APTR)M_CACHE_CLEAR },
    { NM_TITLE, L(MSG_MODE), 0, 0, 0, 0 },
    { NM_ITEM, L(MSG_MODE_PAN), 0, CHECKIT | CHECKED, MX(0), (APTR)(M_MODE + 0) },
    { NM_ITEM, L(MSG_MODE_SELECT), 0, CHECKIT, MX(1), (APTR)(M_MODE + 1) },
    { NM_ITEM, L(MSG_MODE_APPEND), 0, CHECKIT, MX(2), (APTR)(M_MODE + 2) },
    { NM_ITEM, L(MSG_MODE_NEWTRK), 0, CHECKIT, MX(3), (APTR)(M_MODE + 3) },
    { NM_ITEM, L(MSG_MODE_NEWRTE), 0, CHECKIT, MX(4), (APTR)(M_MODE + 4) },
    { NM_ITEM, L(MSG_MODE_WPT), 0, CHECKIT, MX(5), (APTR)(M_MODE + 5) },
    { NM_ITEM, L(MSG_MODE_MEASURE), 0, CHECKIT, MX(6), (APTR)(M_MODE + 6) },
    { NM_END, 0, 0, 0, 0, 0 }
};

static am_doc doc;
static struct Menu *menus;
static int mode = MODE_PAN;
static char title[160];
static am_prefs prefs;
static am_gpx measure;          /* line 0: the points of the distance measurement */
static am_wpt pin;              /* last found place */
static int have_pin;
static am_srtm *srtm;
static struct Screen *pub;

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
    char b[64];
    am_file *f = am_fopen(VIEW_FILE, 1);
    if (!f) return;
    c.x = view.cx; c.y = view.cy;
    am_world_to_geo(&c, &lat, &lon);
    snprintf(b, sizeof b, "%.6f %.6f %d\n", lat, lon, view.zoom);
    am_fwrite(f, b, (long)strlen(b));
    am_fclose(f);
}

static void show_status(void)
{
    char s[128];
    am_wpt c;
    double lat, lon;
    c.x = view.cx; c.y = view.cy;
    am_world_to_geo(&c, &lat, &lon);
    if (mode == MODE_MEASURE) {
        if (measure.n && measure.lines[0].n >= 2) {
            am_stats st;
            char d[32];
            am_track_stats(&measure.lines[0], 0, &st);
            am_format_distance(st.length_m, d, sizeof d);
            snprintf(s, sizeof s, T(MSG_DISTANCE), d);
        } else snprintf(s, sizeof s, "%s", T(MSG_MEASURE_HINT));
    } else if (am_fetch_offline())
        snprintf(s, sizeof s, "%.4f %.4f  z=%d  %s  %s", lat, lon, view.zoom, T(MSG_OFFLINE), T(mode_names[mode]));
    else
        snprintf(s, sizeof s, "%.4f %.4f  z=%d  %s=%d  %s", lat, lon, view.zoom, T(MSG_QUEUE), am_fetch_pending(), T(mode_names[mode]));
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
        if (m->msg.mn_Length == sizeof(struct am_search_msg)) {
            struct am_search_msg *sm = (struct am_search_msg *)m;
            am_searchwin_results(sm->query, sm->places, sm->n);
            ReplyMsg(&m->msg);
            continue;
        }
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

/* ---- GPX document ---- */

static const char *doc_name(void)
{
    return doc.path[0] ? am_doc_name(&doc) : T(MSG_UNNAMED);
}

static void update_title(void)
{
    snprintf(title, sizeof title, "AmiMaps %s - %s%s", AM_VERSION, doc_name(), am_edit_dirty(doc.e) ? " *" : "");
    if (!doc.path[0] && !doc.g.n) snprintf(title, sizeof title, "AmiMaps %s", AM_VERSION);
    SetWindowTitles(win, (CONST_STRPTR)title, (CONST_STRPTR)-1);
}

static void fix_selection(void)
{
    if (doc.sel_line >= doc.g.n) doc.sel_line = doc.sel_pt = -1;
    if (doc.sel_line >= 0 && doc.sel_pt >= doc.g.lines[doc.sel_line].n) doc.sel_pt = doc.g.lines[doc.sel_line].n - 1;
}

/* After every change of the document or the selection. */
static void doc_changed(void)
{
    fix_selection();
    am_overlay_invalidate();
    am_render_set_gpx(&doc.g, doc.sel_line, doc.sel_pt);
    am_render_all(&view, &store);
    update_title();
    show_status();
    if (am_profile_sigmask())
        am_profile_update(doc.sel_line >= 0 ? &doc.g.lines[doc.sel_line] : NULL, doc.sel_pt);
}

static void message(const char *text)
{
    am_ui_ask(win, "AmiMaps", text, T(MSG_OK));
}

static int do_save(int as)
{
    char path[256], err[96];
    strcpy(path, doc.path);
    if ((as || !path[0]) && !am_ui_file(win, T(MSG_SAVE_TITLE), 1, 0, path, sizeof path)) return 0;
    am_ui_busy(win, 1);
    if (am_doc_save(&doc, path, err, sizeof err)) {
        char m[400];
        am_ui_busy(win, 0);
        snprintf(m, sizeof m, T(MSG_CANNOT_SAVE), path, err);
        message(m);
        return 0;
    }
    am_ui_busy(win, 0);
    update_title();
    return 1;
}

/* Returns 1 when it is fine to drop the document (saved, discarded or unchanged). */
static int may_discard(void)
{
    char q[320];
    if (!am_edit_dirty(doc.e)) return 1;
    snprintf(q, sizeof q, T(MSG_ASK_SAVE), doc_name());
    switch (am_ui_ask(win, "AmiMaps", q, T(MSG_SAVE_DISCARD_CANCEL))) {
    case 1: return do_save(0);
    case 2: return 1;
    default: return 0;
    }
}

/* Centres the map on all points and picks the deepest zoom (up to 17) that shows them. */
static void fit_all(void)
{
    int i, k, z, any = 0;
    int32_t x0 = 0, x1 = 0, y0 = 0, y1 = 0;
    for (i = 0; i < doc.g.n; i++)
        for (k = 0; k < doc.g.lines[i].n; k++) {
            const am_wpt *w = &doc.g.lines[i].pts[k].w;
            if (!any || w->x < x0) x0 = w->x;
            if (!any || w->x > x1) x1 = w->x;
            if (!any || w->y < y0) y0 = w->y;
            if (!any || w->y > y1) y1 = w->y;
            any = 1;
        }
    if (!any) return;
    for (z = 17; z > 0; z--) {
        int sh = AM_ZMAX - z;
        if (((x1 - x0) >> sh) <= view.w * 9 / 10 && ((y1 - y0) >> sh) <= view.h * 9 / 10) break;
    }
    view.cx = x0 + (x1 - x0) / 2;
    view.cy = y0 + (y1 - y0) / 2;
    view.zoom = z;
    am_view_pan(&view, 0, 0);   /* clamps y */
    doc_changed();
    view_changed();
}

static int do_open(const char *given)
{
    char path[256], err[96];
    if (!may_discard()) return 0;
    if (given) { strncpy(path, given, sizeof path - 1); path[sizeof path - 1] = 0; }
    else {
        strcpy(path, doc.path);
        if (!am_ui_file(win, T(MSG_OPEN_TITLE), 0, 0, path, sizeof path)) return 0;
    }
    am_ui_busy(win, 1);
    if (am_doc_load(&doc, path, err, sizeof err)) {
        char m[400];
        am_ui_busy(win, 0);
        snprintf(m, sizeof m, T(MSG_CANNOT_OPEN), path, err);
        message(m);
        return 0;
    }
    am_ui_busy(win, 0);
    fit_all();
    doc_changed();
    return 1;
}

static void screen_point(int x, int y, am_pt *p)
{
    am_wpt w;
    double lat, lon;
    am_view_screen_to_world(&view, x, y, &w);
    am_world_to_geo(&w, &lat, &lon);
    memset(p, 0, sizeof *p);
    am_gpx_pt_set(p, lat, lon);
}

static void set_mode(int m)
{
    int k;
    mode = m;
    if (menus) {
        ClearMenuStrip(win);
        for (k = 0; k < NMODES; k++) {
            struct MenuItem *it = ItemAddress(menus, FULLMENUNUM(MODE_MENU, k, NOSUB));
            if (it) it->Flags = k == m ? it->Flags | CHECKED : it->Flags & ~CHECKED;
        }
        ResetMenuStrip(win, menus);
    }
    show_status();
}

static int sel_is_line(void)
{
    return doc.sel_line >= 0 && doc.g.lines[doc.sel_line].kind != AM_LINE_WPT;
}

static void edit_waypoint(void)
{
    /* GPX text is UTF-8, the screen shows the 8-bit set of the user's language */
    char name[256], desc[256], uname[3 * 256], udesc[3 * 256];
    const am_pt *p;
    if (doc.sel_line < 0 || doc.sel_pt < 0) { message(T(MSG_SEL_POINT)); return; }
    p = &doc.g.lines[doc.sel_line].pts[doc.sel_pt];
    am_text_from_utf8(am_gpx_s(&doc.g, p->name), name, sizeof name, am_codeset());
    am_text_from_utf8(am_gpx_s(&doc.g, p->desc), desc, sizeof desc, am_codeset());
    if (!am_ui_form(win, T(MSG_POINT_NAME), T(MSG_NAME), name, T(MSG_DESC), desc, sizeof name, NULL, NULL)) return;
    am_text_to_utf8(name, uname, sizeof uname, am_codeset());
    am_text_to_utf8(desc, udesc, sizeof udesc, am_codeset());
    if (am_edit_set_text(doc.e, &doc.g, doc.sel_line, doc.sel_pt, uname, udesc) == 0) doc_changed();
}

static void delete_selected(void)
{
    if (doc.sel_line < 0 || doc.sel_pt < 0) return;
    if (am_edit_replace(doc.e, &doc.g, doc.sel_line, doc.sel_pt, 1, NULL, 0) == 0) {
        if (doc.sel_pt > 0 || doc.g.lines[doc.sel_line].n == 0) doc.sel_pt--;
        doc_changed();
    }
}

/* Point drag in select mode: the point follows the mouse; one undo step on release. */
static struct { int on, moved, line, pt; am_pt orig; } move;

static int move_valid(void)
{
    return move.line >= 0 && move.line < doc.g.n && move.pt >= 0 && move.pt < doc.g.lines[move.line].n;
}

/* Any key or menu command during a drag ends it first: the point goes back where it was. */
static void move_cancel(void)
{
    if (!move.on) return;
    if (move.moved && move_valid()) doc.g.lines[move.line].pts[move.pt] = move.orig;
    move.on = move.moved = 0;
    doc_changed();
}

/* ---- distance measurement and the found-place pin: drawn over the map, not part of the GPX ---- */

static void marks_changed(void)
{
    am_render_set_marks(measure.n && measure.lines[0].n ? &measure.lines[0] : NULL, have_pin ? &pin : NULL);
    am_render_all(&view, &store);
    show_status();
}

static void measure_add(int x, int y)
{
    am_pt p;
    if (!measure.n && am_gpx_line_new(&measure, AM_LINE_RTE, 0) < 0) return;
    screen_point(x, y, &p);
    am_gpx_pts_replace(&measure, 0, measure.lines[0].n, 0, &p, 1);
    marks_changed();
}

static void measure_undo(int all)
{
    if (!measure.n || !measure.lines[0].n) return;
    if (all) am_gpx_pts_replace(&measure, 0, 0, measure.lines[0].n, NULL, 0);
    else am_gpx_pts_replace(&measure, 0, measure.lines[0].n - 1, 1, NULL, 0);
    marks_changed();
}

static void go_to_place(const am_place *pl)
{
    am_geo_to_world(pl->lat, pl->lon, &pin);
    have_pin = 1;
    view.cx = pin.x;
    view.cy = pin.y;
    view.zoom = am_search_zoom(pl, view.w, view.h);
    am_view_pan(&view, 0, 0);   /* clamps y */
    marks_changed();
    view_changed();
}

static void click_edit(int x, int y, int dbl, int *pan_drag)
{
    am_pt p;
    int l, k;
    switch (mode) {
    case MODE_MEASURE:
        (void)dbl;
        measure_add(x, y);
        break;
    case MODE_SELECT:
        if (am_overlay_hit(&doc.g, &view, x, y, 6, &l, &k)) {
            doc.sel_line = l;
            doc.sel_pt = k;
            if (dbl && doc.g.lines[l].kind == AM_LINE_WPT) { doc_changed(); edit_waypoint(); return; }
            move.on = 1;
            move.moved = 0;
            move.line = l;
            move.pt = k;
            move.orig = doc.g.lines[l].pts[k];
        } else {
            doc.sel_line = doc.sel_pt = -1;
            *pan_drag = 1;
        }
        doc_changed();
        break;
    case MODE_APPEND:
        if (!sel_is_line()) { message(T(MSG_SEL_LINE_APPEND)); break; }
        screen_point(x, y, &p);
        k = doc.sel_pt >= 0 ? doc.sel_pt + 1 : doc.g.lines[doc.sel_line].n;
        if (am_edit_replace(doc.e, &doc.g, doc.sel_line, k, 0, &p, 1) == 0) doc.sel_pt = k;
        doc_changed();
        break;
    case MODE_NEWTRK:
    case MODE_NEWRTE:
        l = am_edit_new_line(doc.e, &doc.g, mode == MODE_NEWTRK ? AM_LINE_TRK : AM_LINE_RTE);
        if (l < 0) break;
        screen_point(x, y, &p);
        if (am_edit_replace(doc.e, &doc.g, l, 0, 0, &p, 1) == 0) { doc.sel_line = l; doc.sel_pt = 0; }
        set_mode(MODE_APPEND);   /* next clicks extend it; Esc ends */
        doc_changed();
        break;
    case MODE_WPT:
        l = am_gpx_wpt_line(&doc.g, 0);
        if (l < 0) l = am_edit_new_line(doc.e, &doc.g, AM_LINE_WPT);   /* undoable, keeps redo indices right */
        if (l < 0) break;
        screen_point(x, y, &p);
        if (am_edit_replace(doc.e, &doc.g, l, doc.g.lines[l].n, 0, &p, 1) == 0) {
            doc.sel_line = l;
            doc.sel_pt = doc.g.lines[l].n - 1;
            doc_changed();
            edit_waypoint();
        }
        break;
    }
}

static void move_to(int x, int y)
{
    am_pt p;
    if (!move.on || !move_valid()) { move.on = 0; return; }
    screen_point(x, y, &p);
    am_gpx_pt_set(&doc.g.lines[move.line].pts[move.pt], p.lat, p.lon);
    move.moved = 1;
}

static void move_end(void)
{
    if (move.on && move.moved && move_valid()) {
        am_pt now = doc.g.lines[move.line].pts[move.pt];
        doc.g.lines[move.line].pts[move.pt] = move.orig;
        am_edit_replace(doc.e, &doc.g, move.line, move.pt, 1, &now, 1);
    }
    if (move.on) doc_changed();
    move.on = 0;
}

static int next_line_of_kind(int line)
{
    int j;
    for (j = line + 1; j < doc.g.n; j++) if (doc.g.lines[j].kind == doc.g.lines[line].kind) return j;
    return -1;
}


/* ---- tools ---- */

/* The selected track or route, or -1 (= all) when nothing or a waypoint is selected. */
static int tool_line(void)
{
    return sel_is_line() ? doc.sel_line : -1;
}

static int has_paths(void)
{
    int i;
    for (i = 0; i < doc.g.n; i++) if (doc.g.lines[i].kind != AM_LINE_WPT && doc.g.lines[i].n) return 1;
    message(T(MSG_NEED_PATH));
    return 0;
}

static void status_note(const char *text)
{
    am_render_status(text);
}

static void tool_fill(void)
{
    char dir[256], tmp[256] = "", note[400];
    int overwrite = 0, n;
    if (!has_paths()) return;
    strcpy(dir, prefs.srtm);
    if (!am_ui_form(win, T(MSG_FILL_TITLE), T(MSG_SRTM_DIR), dir, NULL, tmp, sizeof dir, T(MSG_OVERWRITE), &overwrite))
        return;
    if (strcmp(dir, prefs.srtm)) {
        strcpy(prefs.srtm, dir);
        am_prefs_save(&prefs, PREFS_FILE);
        if (srtm) am_srtm_close(srtm);
        srtm = NULL;
    }
    if (!srtm && !(srtm = am_srtm_open(prefs.srtm))) { message(T(MSG_NO_MEMORY)); return; }
    am_ui_busy(win, 1);
    n = am_tool_fill(doc.e, &doc.g, srtm, tool_line(), overwrite);
    am_ui_busy(win, 0);
    if (n == 0) {
        snprintf(note, sizeof note, T(MSG_NO_HEIGHTS), prefs.srtm);
        message(note);
        return;
    }
    doc_changed();
    snprintf(note, sizeof note, T(MSG_FILLED), n);
    status_note(note);
}

static void tool_profile(void)
{
    if (!sel_is_line()) { message(T(MSG_SEL_LINE)); return; }
    if (am_profile_open(pub, &doc.g.lines[doc.sel_line], doc.sel_pt)) message(T(MSG_PROFILE_FAIL));
}

static void tool_stats(void)
{
    am_stats st;
    char txt[400], head[64];
    if (!has_paths()) return;
    am_tool_stats(&doc.g, tool_line(), &st);
    {
        static const char *lab[8];
        lab[0] = T(MSG_ST_POINTS); lab[1] = T(MSG_ST_LENGTH); lab[2] = T(MSG_ST_ASCENT); lab[3] = T(MSG_ST_DESCENT);
        lab[4] = T(MSG_ST_LOWEST); lab[5] = T(MSG_ST_HIGHEST); lab[6] = T(MSG_ST_TIME); lab[7] = T(MSG_ST_SPEED);
        am_tool_format_stats(&st, lab, txt, sizeof txt);
    }
    if (tool_line() >= 0) {
        const char *name = am_gpx_s(&doc.g, doc.g.lines[doc.sel_line].name);
        if (*name) am_text_from_utf8(name, head, sizeof head, am_codeset());
        else snprintf(head, sizeof head, "%s", T(MSG_SEL_LINE_NAME));
    } else snprintf(head, sizeof head, "%s", T(MSG_ALL_LINES));
    {
        char all[480];
        snprintf(all, sizeof all, "%s\n\n%s", head, txt);
        am_ui_ask(win, T(MSG_STATS), all, T(MSG_OK));
    }
}

static int ask_number(const char *title, const char *label, double *v)
{
    char b[32], tmp[4] = "";
    snprintf(b, sizeof b, "%g", *v);
    while (am_ui_form(win, title, label, b, NULL, tmp, sizeof b, NULL, NULL)) {
        char *end;
        double x = strtod(b, &end);
        if (end != b && x > 0) { *v = x; return 1; }
        message(T(MSG_NUMBER));
    }
    return 0;
}

static void tool_simplify(void)
{
    static double tol = 10;
    int before, after;
    char note[64];
    if (!has_paths() || !ask_number(T(MSG_SIMPLIFY_TITLE), T(MSG_TOLERANCE), &tol)) return;
    am_ui_busy(win, 1);
    after = am_tool_simplify(doc.e, &doc.g, tool_line(), tol, &before);
    am_ui_busy(win, 0);
    if (after < 0) { message(T(MSG_NO_MEMORY)); return; }
    doc.sel_pt = -1;   /* point numbers changed */
    doc_changed();
    snprintf(note, sizeof note, T(MSG_SIMPLIFIED), before, after);
    status_note(note);
}

static void tool_smooth(void)
{
    static double win_pts = 5;
    if (!has_paths() || !ask_number(T(MSG_SMOOTH_TITLE), T(MSG_WINDOW_PTS), &win_pts)) return;
    if (am_tool_smooth(doc.e, &doc.g, tool_line(), (int)win_pts) == 0) { message(T(MSG_NOTHING_SMOOTH)); return; }
    doc_changed();
}

static void tool_settings(void)
{
    char cache[256], dir[256];
    strcpy(cache, prefs.cache);
    strcpy(dir, prefs.srtm);
    if (!am_ui_form(win, T(MSG_SETTINGS_TITLE), T(MSG_CACHE_DIR), cache, T(MSG_SRTM_DIR), dir, sizeof cache, NULL, NULL)) return;
    if (strcmp(dir, prefs.srtm) && srtm) { am_srtm_close(srtm); srtm = NULL; }
    if (strcmp(cache, prefs.cache)) message(T(MSG_CACHE_RESTART));
    strcpy(prefs.cache, cache);
    strcpy(prefs.srtm, dir);
    if (am_prefs_save(&prefs, PREFS_FILE)) message(T(MSG_PREFS_FAIL));
}

static unsigned long cache_mb_used(void) { return (unsigned long)((am_fetch_cache_bytes() + 524288u) >> 20); }

static void tool_cache(void)
{
    char title[160], limit[16], empty[4] = "";
    int on = prefs.cache_on;
    long mb;
    snprintf(title, sizeof title, T(MSG_CACHE_TITLE), cache_mb_used(), am_fetch_cache_scanning() ? T(MSG_CACHE_COUNTING) : "");
    snprintf(limit, sizeof limit, "%d", prefs.cache_mb);
    if (!am_ui_form(win, title, T(MSG_CACHE_LIMIT), limit, NULL, empty, 6, T(MSG_CACHE_ON), &on)) return;
    mb = strtol(limit, NULL, 10);
    if (mb < AM_CACHE_MB_MIN) mb = AM_CACHE_MB_MIN;
    if (mb > AM_CACHE_MB_MAX) mb = AM_CACHE_MB_MAX;
    prefs.cache_mb = (int)mb;
    prefs.cache_on = on != 0;
    am_fetch_cache_config(prefs.cache_on, (uint32_t)prefs.cache_mb << 20);
    if (am_prefs_save(&prefs, PREFS_FILE)) message(T(MSG_PREFS_FAIL));
}

static void tool_cache_clear(void)
{
    char text[200];
    int n;
    snprintf(text, sizeof text, T(MSG_CACHE_CLEAR_ASK), cache_mb_used());
    if (am_ui_ask(win, T(MSG_CACHE_MENU), text, T(MSG_DELETE_CANCEL)) != 1) return;
    am_ui_busy(win, 1);
    n = am_fetch_cache_clear();
    am_ui_busy(win, 0);
    snprintf(text, sizeof text, T(MSG_CACHE_CLEARED), n);
    message(text);
}

/* Returns 1 when the program should quit. */
static int menu_command(int id)
{
    switch (id) {
    case M_OPEN: do_open(NULL); break;
    case M_SAVE: do_save(0); break;
    case M_SAVEAS: do_save(1); break;
    case M_QUIT: return may_discard();
    case M_UNDO: if (am_edit_undo(doc.e, &doc.g)) doc_changed(); break;
    case M_REDO: if (am_edit_redo(doc.e, &doc.g)) doc_changed(); break;
    case M_DELETE: delete_selected(); break;
    case M_SPLIT:
        if (!sel_is_line() || am_edit_split(doc.e, &doc.g, doc.sel_line, doc.sel_pt))
            message(T(MSG_SEL_SPLIT));
        else { doc.sel_line++; doc.sel_pt = 0; doc_changed(); }
        break;
    case M_JOIN: {
        int j = sel_is_line() ? next_line_of_kind(doc.sel_line) : -1;
        if (j < 0 || am_edit_join(doc.e, &doc.g, doc.sel_line, j)) message(T(MSG_SEL_JOIN));
        else doc_changed();
        break;
    }
    case M_WPT: edit_waypoint(); break;
    case M_ZIN: zoom_at(1, view.w / 2, view.h / 2); break;
    case M_ZOUT: zoom_at(-1, view.w / 2, view.h / 2); break;
    case M_FIT: fit_all(); break;
    case M_SEARCH: if (am_searchwin_open(win)) message(T(MSG_NO_MEMORY)); break;
    case M_FILL: tool_fill(); break;
    case M_PROFILE: tool_profile(); break;
    case M_STATS: tool_stats(); break;
    case M_SIMPLIFY: tool_simplify(); break;
    case M_SMOOTH: tool_smooth(); break;
    case M_SETTINGS: tool_settings(); break;
    case M_CACHE: tool_cache(); break;
    case M_CACHE_CLEAR: tool_cache_clear(); break;
    default:
        if (id >= M_MODE && id < M_MODE + NMODES) set_mode(id - M_MODE);
    }
    return 0;
}

int main(int argc, char **argv)
{
    static const char tmpl[] = "FILE,LAT/K,LON/K,ZOOM/K/N,OFFLINE/S,BENCH/S,LANGUAGE/K";
    am_arg_t args[7] = { 0, 0, 0, 0, 0, 0, 0 };
    struct RDArgs *ra;
    struct Screen *scr = NULL;
    APTR vi = NULL;
    uint8_t *tiles = NULL;
    double lat, lon;
    LONG zoom;
    am_wpt c;
    char root[256], wb_file[256] = "";
    int quit = 0, panning = 0, dragging = 0, lastx = 0, lasty = 0, rc = 20;
    ULONG lsecs = 0, lmicros = 0;

    am_ms();   /* opens timer.device before the fetcher process may use it */
    if (am_doc_init(&doc)) return 20;
    am_gpx_init(&measure);
    if (argc == 0) {
        /* Workbench: a GPX project icon double-clicked with AmiMaps as default tool comes as the second arg */
        struct WBStartup *wbs = (struct WBStartup *)argv;
        ra = NULL;
        if (wbs->sm_NumArgs > 1 && NameFromLock(wbs->sm_ArgList[1].wa_Lock, (STRPTR)wb_file, sizeof wb_file - 32))
            AddPart((STRPTR)wb_file, (CONST_STRPTR)wbs->sm_ArgList[1].wa_Name, sizeof wb_file);
    } else {
        ra = ReadArgs((CONST_STRPTR)tmpl, args, NULL);
        if (!ra) { PrintFault(IoErr(), (CONST_STRPTR)"AmiMaps"); am_doc_free(&doc); return 10; }
    }
    am_locale_open(args[6] ? (const char *)args[6] : NULL);
    {
        struct NewMenu *m;
        for (m = menu_def; m->nm_Type != NM_END; m++)
            if (m->nm_Label != NM_BARLABEL) m->nm_Label = (STRPTR)T((int)(IPTR)m->nm_Label - 1);
    }
    view_load(&lat, &lon, &zoom);
    if (args[1]) lat = atof((const char *)args[1]);
    if (args[2]) lon = atof((const char *)args[2]);
    if (args[3]) zoom = (LONG)args[3];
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
        WA_Title, AM_TAG("AmiMaps " AM_VERSION), WA_PubScreen, AM_TAG(scr),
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
    am_prefs_defaults(&prefs, root);
    am_prefs_load(&prefs, PREFS_FILE);
    pub = scr;
    am_fetch_cache_config(prefs.cache_on, (uint32_t)prefs.cache_mb << 20);
    if (am_fetch_start(tile_port, prefs.cache, !args[4]) < 0) { printf("AmiMaps: cannot start the loader\n"); goto out; }

    am_render_resize(&view);
    am_render_all(&view, &store);
    view_changed();

    if (args[0]) do_open((char *)args[0]);
    else if (wb_file[0]) do_open(wb_file);
    if (args[5]) { bench(); quit = 2; }   /* with FILE: measures panning over the loaded track */
    rc = 0;
    while (!quit) {
        struct IntuiMessage *im;
        int pdx = 0, pdy = 0, moved = 0, movex = 0, movey = 0;
        ULONG sig = Wait(1L << win->UserPort->mp_SigBit | 1L << tile_port->mp_SigBit |
                         1L << timer_port->mp_SigBit | am_profile_sigmask() | am_searchwin_sigmask() | SIGBREAKF_CTRL_C);
        if (sig & SIGBREAKF_CTRL_C) quit = 1;
        if (GetMsg(timer_port)) {
            timer_busy = 0;
            want_tiles(1);
            /* Failed tiles wait out a back-off in the queue; asking again later retries them. */
            if (!am_fetch_offline() && !visible_ready()) timer_restart(RETRY_SECS);
        }
        if (take_tiles()) show_status();
        if (sig & am_searchwin_sigmask()) {
            char q[128];
            am_place pl;
            int r = am_searchwin_handle(q, sizeof q, &pl);
            if (r == AM_SW_QUERY) {
                am_wpt c;
                double lat, lon;
                c.x = view.cx; c.y = view.cy;
                am_world_to_geo(&c, &lat, &lon);
                am_fetch_search(q, lat, lon, view.zoom);   /* places near the map centre come first */
            } else if (r == AM_SW_PICK) go_to_place(&pl);
        }
        if (sig & am_profile_sigmask()) {
            int k = am_profile_handle();
            if (k >= 0 && doc.sel_line >= 0) {
                int32_t x, y;
                doc.sel_pt = k;
                am_overlay_screen(&view, &doc.g.lines[doc.sel_line].pts[k].w, &x, &y);
                if (x < 0 || y < 0 || x >= view.w || y >= view.h) {   /* off screen: centre on it */
                    view.cx = doc.g.lines[doc.sel_line].pts[k].w.x;
                    view.cy = doc.g.lines[doc.sel_line].pts[k].w.y;
                    view_changed();
                }
                doc_changed();
            }
        }
        while ((im = GT_GetIMsg(win->UserPort)) != NULL) {
            ULONG cls = im->Class;
            UWORD code = im->Code, qual = im->Qualifier;
            int mx = im->MouseX, my = im->MouseY, x, y;
            ULONG secs = im->Seconds, micros = im->Micros;
            GT_ReplyIMsg(im);
            switch (cls) {
            case IDCMP_CLOSEWINDOW: quit = may_discard(); break;
            case IDCMP_NEWSIZE:
                am_render_resize(&view);
                am_render_all(&view, &store);
                view_changed();
                break;
            case IDCMP_REFRESHWINDOW: am_render_refresh(&view, &store); break;
            case IDCMP_MOUSEBUTTONS:
                if ((code == SELECTDOWN || code == MIDDLEDOWN) && am_render_inside(mx, my, &x, &y)) {
                    int dbl = code == SELECTDOWN && DoubleClick(lsecs, lmicros, secs, micros);
                    lastx = mx; lasty = my;
                    if (code == MIDDLEDOWN || mode == MODE_PAN || (qual & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT))) {
                        if (dbl) { zoom_at(1, x, y); lsecs = lmicros = 0; break; }
                        dragging = 1;
                    } else {
                        panning = 0;
                        click_edit(x, y, dbl, &panning);
                        dragging = panning;
                    }
                    if (code == SELECTDOWN) { lsecs = secs; lmicros = micros; }
                } else if (code == SELECTUP || code == MIDDLEUP) {
                    dragging = 0;
                    if (move.on) move_end();
                }
                break;
            case IDCMP_MOUSEMOVE:
                if (dragging) { pdx += lastx - mx; pdy += lasty - my; lastx = mx; lasty = my; }
                else if (move.on && am_render_inside(mx, my, &x, &y)) moved = 1, movex = x, movey = y;
                break;
            case IDCMP_RAWKEY:
                if (code < 0x60 || (code > 0x67 && code < 0x7A)) move_cancel();   /* key down; not Shift/Alt/Ctrl/Amiga, not the wheel */
                if (code == 0x7A || code == 0x7B) {   /* NewMouse wheel up / down */
                    if (!am_render_inside(mx, my, &x, &y)) { x = view.w / 2; y = view.h / 2; }
                    zoom_at(code == 0x7A ? 1 : -1, x, y);
                } else if (code == 0x4C) pdy -= view.h / 4;
                else if (code == 0x4D) pdy += view.h / 4;
                else if (code == 0x4E) pdx += view.w / 4;
                else if (code == 0x4F) pdx -= view.w / 4;
                else if (code >= 0x50 && code < 0x50 + NMODES) set_mode(code - 0x50);   /* F1..F7 */
                break;
            case IDCMP_VANILLAKEY:
                move_cancel();
                if (code == '+' || code == '=') zoom_at(1, view.w / 2, view.h / 2);
                else if (code == '-') zoom_at(-1, view.w / 2, view.h / 2);
                else if (mode == MODE_MEASURE && (code == 27 || code == 8 || code == 127)) measure_undo(code == 27);
                else if (code == 27) {   /* Esc ends drawing, then deselects, then removes the pin */
                    if (mode == MODE_APPEND || mode == MODE_NEWTRK || mode == MODE_NEWRTE) set_mode(MODE_SELECT);
                    else if (doc.sel_line >= 0) { doc.sel_line = doc.sel_pt = -1; doc_changed(); }
                    else if (have_pin) { have_pin = 0; marks_changed(); }
                } else if (code == 8 || code == 127) delete_selected();   /* Backspace, Del */
                break;
            case IDCMP_MENUPICK: {
                move_cancel();
                UWORD sel = code;
                while (sel != MENUNULL) {
                    struct MenuItem *item = ItemAddress(menus, sel);
                    if (!item) break;
                    if (menu_command((int)(am_tag_t)GTMENUITEM_USERDATA(item))) quit = 1;
                    if (quit) break;
                    sel = item->NextSelect;
                }
                break;
            }
            }
        }
        if (pdx || pdy) pan(pdx, pdy);   /* one scroll per loop turn, however many moves came in */
        if (moved) { move_to(movex, movey); am_overlay_invalidate(); am_render_all(&view, &store); moved = 0; }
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
    am_render_set_gpx(NULL, -1, -1);
    am_render_set_marks(NULL, NULL);
    am_searchwin_close();
    am_gpx_free(&measure);
    am_profile_close();
    if (srtm) am_srtm_close(srtm);
    am_overlay_free();
    am_doc_free(&doc);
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
    am_locale_close();
    return rc;
}
