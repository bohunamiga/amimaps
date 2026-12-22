#include <string.h>
#include <stdlib.h>
#include <exec/memory.h>
#include <graphics/gfx.h>
#include <graphics/gfxmacros.h>
#include <graphics/rpattr.h>
#include <graphics/regions.h>
#include <graphics/clip.h>
#include <graphics/layers.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <proto/layers.h>
#include "amiga/render.h"
#include "core/overlay.h"
#if defined(__mc68000__) || defined(__m68k__)
#include "amiga/c2p_040.h"
#include "amiga/c2p_bm_040.h"
#define AM_HAVE_C2P 1
#else
#define AM_HAVE_C2P 0
#endif
#include "core/platform.h"

uint32_t am_render_t_scroll, am_render_t_fill, am_render_t_put, am_render_t_refresh;

#define BAND 32            /* rows per band: one band never crosses a tile row */
#define NCOMP 16           /* stand-in tiles kept between frames */

am_pen_mix am_render_mix[64];

static struct Window *win;
static struct Screen *scr;
static int ax, ay, aw, ah, sbh, maxw;
static int use_c2p;
static uint8_t *chunky;    /* fast RAM, maxw x BAND */
static uint8_t *chip;      /* chip RAM, 8 contiguous planes of one band */
static LONG pens[64];
static int npens;
static uint8_t bg, grey_a, grey_b;
static char status[128];
static const am_gpx *gpx;
static int gpx_line = -1, gpx_pt = -1;
static const am_line *mark_line;
static const am_wpt *mark_pin;
static am_overlay_pens opens;
static LONG overlay_pens[6] = { -1, -1, -1, -1, -1, -1 };

static struct { am_tile_id id; int valid; uint32_t used; uint8_t *px; } comp[NCOMP];
static uint32_t comp_clock;

static uint8_t pen_for(uint8_t r, uint8_t g, uint8_t b)
{
    uint8_t rgb[3];
    rgb[0] = r; rgb[1] = g; rgb[2] = b;
    return am_render_mix[am_pal_nearest(rgb)].a;
}

int am_render_init(struct Window *w, struct Screen *s)
{
    struct ColorMap *cm = s->ViewPort.ColorMap;
    uint8_t pen_rgb[64][3], pen_no[64];
    int i, n = 0;
#if AM_HAVE_C2P
    struct BitMap *sbm = s->RastPort.BitMap;
#endif
    win = w;
    scr = s;
#if AM_HAVE_C2P
    use_c2p = GetBitMapAttr(sbm, BMA_DEPTH) == 8 && (GetBitMapAttr(sbm, BMA_FLAGS) & BMF_STANDARD);
#else
    use_c2p = 0;
#endif
    maxw = ((s->Width + 31) & ~31) + 32;
    chunky = AllocVec(maxw * BAND, MEMF_ANY);
    chip = use_c2p ? AllocVec(maxw / 8 * BAND * 8, MEMF_CHIP) : NULL;
    if (!chunky || (use_c2p && !chip)) return -1;
    for (i = 0; i < NCOMP; i++) {
        comp[i].px = AllocVec(65536, MEMF_ANY);
        if (!comp[i].px) return -1;
    }
    npens = am_map_ncolors;
    for (i = 0; i < npens; i++) {
        ULONG rgb[3];
        int j;
        pens[i] = ObtainBestPen(cm, am_map_pal[i][0] * 0x01010101UL, am_map_pal[i][1] * 0x01010101UL,
                                am_map_pal[i][2] * 0x01010101UL,
                                OBP_Precision, PRECISION_EXACT, OBP_FailIfBad, FALSE, TAG_DONE);
        if (pens[i] < 0) continue;
        for (j = 0; j < n && pen_no[j] != (uint8_t)pens[i]; j++) ;
        if (j < n) continue;
        GetRGB32(cm, pens[i], 1, rgb);
        pen_rgb[n][0] = rgb[0] >> 24; pen_rgb[n][1] = rgb[1] >> 24; pen_rgb[n][2] = rgb[2] >> 24;
        pen_no[n++] = (uint8_t)pens[i];
    }
    if (n == 0) return -1;
    am_pal_pen_plan((const uint8_t (*)[3])pen_rgb, pen_no, n, am_render_mix);
    bg = pen_for(0xa8, 0xa8, 0xa8);
    grey_a = pen_for(0xd8, 0xd8, 0xd8);
    grey_b = pen_for(0xe8, 0xe8, 0xe8);
    sbh = s->RastPort.TxHeight + 4;
    {
        /* track red, route blue, waypoint yellow, selection magenta, selected line orange, outline black */
        static const uint8_t c[6][3] = { { 0xd0, 0x10, 0x10 }, { 0x10, 0x30, 0xe0 }, { 0xf0, 0xd0, 0x00 },
                                         { 0xff, 0x00, 0xff }, { 0xff, 0x80, 0x00 }, { 0x00, 0x00, 0x00 } };
        uint8_t *dst[6];
        dst[0] = &opens.trk; dst[1] = &opens.rte; dst[2] = &opens.wpt; dst[3] = &opens.sel; dst[4] = &opens.sel_line; dst[5] = &opens.outline;
        for (i = 0; i < 6; i++) {
            overlay_pens[i] = ObtainBestPen(cm, c[i][0] * 0x01010101UL, c[i][1] * 0x01010101UL, c[i][2] * 0x01010101UL,
                                            OBP_Precision, PRECISION_IMAGE, TAG_DONE);
            *dst[i] = overlay_pens[i] >= 0 ? (uint8_t)overlay_pens[i] : pen_for(c[i][0], c[i][1], c[i][2]);
        }
    }
    return 0;
}

void am_render_free(void)
{
    int i;
    if (win) WaitBlit();
    for (i = 0; i < npens; i++) if (pens[i] >= 0) ReleasePen(scr->ViewPort.ColorMap, pens[i]);
    npens = 0;
    for (i = 0; i < 6; i++) if (overlay_pens[i] >= 0 && scr) ReleasePen(scr->ViewPort.ColorMap, overlay_pens[i]);
    memset(overlay_pens, 0xff, sizeof overlay_pens);
    for (i = 0; i < NCOMP; i++) { FreeVec(comp[i].px); comp[i].px = NULL; }
    FreeVec(chunky); chunky = NULL;
    FreeVec(chip); chip = NULL;
    win = NULL;
}

void am_render_resize(am_view *v)
{
    ax = win->BorderLeft;
    ay = win->BorderTop;
    aw = win->Width - win->BorderLeft - win->BorderRight;
    ah = win->Height - win->BorderTop - win->BorderBottom - sbh;
    if (aw < 1) aw = 1;
    if (ah < 1) ah = 1;
    v->w = aw;
    v->h = ah;
    am_view_pan(v, 0, 0);   /* re-clamp y for the new height */
}

int am_render_inside(int wx, int wy, int *x, int *y)
{
    *x = wx - ax;
    *y = wy - ay;
    return *x >= 0 && *y >= 0 && *x < aw && *y < ah;
}

static int same(const am_tile_id *a, const am_tile_id *b) { return a->x == b->x && a->y == b->y && a->z == b->z; }

static const uint8_t *tile_px(am_store *st, const am_tile_id *id)
{
    const uint8_t *p = am_store_get(st, id);
    int i, victim = 0;
    if (p) return p;
    for (i = 0; i < NCOMP; i++)
        if (comp[i].valid && same(&comp[i].id, id)) { comp[i].used = ++comp_clock; return comp[i].px; }
    for (i = 0; i < NCOMP; i++) {
        if (!comp[i].valid) { victim = i; break; }
        if (comp[i].used < comp[victim].used) victim = i;
    }
    am_store_compose(st, id, grey_a, grey_b, comp[victim].px);
    comp[victim].id = *id;
    comp[victim].valid = 1;
    comp[victim].used = ++comp_clock;
    return comp[victim].px;
}

/* Fills `rows` chunky rows (stride bw) starting at map-area (x, y); the rows lie in one world band. */
static void fill_band(const am_view *v, am_store *st, int x, int y, int rows, int bw)
{
    int s = AM_ZMAX - v->zoom, col = 0, r;
    int32_t world = (int32_t)AM_TILE << v->zoom, tiles = (int32_t)1 << v->zoom;
    int32_t wy = (v->cy >> s) - v->h / 2 + y;
    int32_t wx = ((v->cx >> s) - v->w / 2 + x) & (world - 1);
    am_tile_id id;
    if (wy < 0 || wy >= world) {
        memset(chunky, bg, bw * rows);
        if (gpx) am_overlay_draw(gpx, v, x, y, bw, rows, chunky, bw, &opens, gpx_line, gpx_pt);
    if (mark_line || mark_pin) am_overlay_marks(v, x, y, bw, rows, chunky, bw, mark_line, opens.sel, mark_pin, opens.trk, opens.outline);
        return;
    }
    id.z = v->zoom;
    id.y = wy >> 8;
    while (col < bw) {
        int off = wx & 255, run = 256 - off;
        const uint8_t *src;
        uint8_t *dst = chunky + col;
        if (run > bw - col) run = bw - col;
        id.x = (wx >> 8) & (tiles - 1);
        src = tile_px(st, &id) + (wy & 255) * 256 + off;
        for (r = 0; r < rows; r++, dst += bw, src += 256) memcpy(dst, src, run);
        col += run;
        wx = (wx + run) & (world - 1);
    }
    if (gpx) am_overlay_draw(gpx, v, x, y, bw, rows, chunky, bw, &opens, gpx_line, gpx_pt);
    if (mark_line || mark_pin) am_overlay_marks(v, x, y, bw, rows, chunky, bw, mark_line, opens.sel, mark_pin, opens.trk, opens.outline);
}

static void put_band(int x, int y, int w, int rows, int bw)
{
#if AM_HAVE_C2P
    if (use_c2p) {
        struct BitMap bm;
        ULONG plane = (ULONG)(bw / 8) * rows;
        int i;
        WaitBlit();   /* the previous band may still be on its way out of chip RAM */
        c2p1x1_8_c5_040_init(bw, rows, 0, plane);
        c2p1x1_8_c5_040(chunky, chip);
        CacheClearE(chip, plane * 8, CACRF_ClearD);
        InitBitMap(&bm, 8, bw, rows);
        for (i = 0; i < 8; i++) bm.Planes[i] = chip + i * plane;
        BltBitMapRastPort(&bm, 0, 0, win->RPort, ax + x, ay + y, w, rows, 0xC0);
    } else
#endif
    {
        WriteChunkyPixels(win->RPort, ax + x, ay + y, ax + x + w - 1, ay + y + rows - 1, chunky, bw);
    }
}

/* Layer-safe path: bands go through a chip strip and a blit (or WriteChunkyPixels), so other
   windows and damage clipping are respected. */
static void rect_layered(const am_view *v, am_store *st, int x, int y, int w, int h)
{
    int s = AM_ZMAX - v->zoom, bw = (w + 31) & ~31, yy;
    int32_t oy = (v->cy >> s) - v->h / 2;
    for (yy = y; yy < y + h;) {
        int rows = BAND - ((oy + yy) & (BAND - 1));
        if (rows > y + h - yy) rows = y + h - yy;
        { uint32_t t0 = am_ms(); fill_band(v, st, x, yy, rows, bw); am_render_t_fill += am_ms() - t0;
          t0 = am_ms(); put_band(x, yy, w, rows, bw); am_render_t_put += am_ms() - t0; }
        yy += rows;
    }
}

/* Locks the window's layer; returns 1 if the whole map area is visible on screen, so it can be
   written straight into the screen bitmap. Inside BeginRefresh() only the damage is in the
   ClipRect list, so this returns 0 there. The caller unlocks with UnlockLayer(). */
static int direct_lock(void)
{
#if !AM_HAVE_C2P
    LockLayer(0, win->WLayer);
    return 0;
#else
    struct Layer *l = win->WLayer;
    struct ClipRect *cr;
    long sx0 = win->LeftEdge + ax, sy0 = win->TopEdge + ay, sx1 = sx0 + aw - 1, sy1 = sy0 + ah - 1, area = 0;
    LockLayer(0, l);
    if (!use_c2p) return 0;
    for (cr = l->ClipRect; cr; cr = cr->Next) {
        long x0 = cr->bounds.MinX > sx0 ? cr->bounds.MinX : sx0, x1 = cr->bounds.MaxX < sx1 ? cr->bounds.MaxX : sx1;
        long y0 = cr->bounds.MinY > sy0 ? cr->bounds.MinY : sy0, y1 = cr->bounds.MaxY < sy1 ? cr->bounds.MaxY : sy1;
        if (x0 > x1 || y0 > y1) continue;
        if (cr->obscured) return 0;
        area += (x1 - x0 + 1) * (y1 - y0 + 1);
    }
    return area == (long)aw * ah;
#endif
}

/* Direct path: c2p from fast RAM straight into the screen bitmap, no blitter. The c2p needs an
   8-pixel aligned screen x and a width in multiples of 32; columns outside that go the layered way. */
static void rect_direct(const am_view *v, am_store *st, int x, int y, int w, int h)
{
#if !AM_HAVE_C2P
    (void)v; (void)st; (void)x; (void)y; (void)w; (void)h;
#else
    int s = AM_ZMAX - v->zoom, sx0 = win->LeftEdge + ax, sy0 = win->TopEdge + ay, yy;
    int xa = ((sx0 + 7) & ~7) - sx0, wd = (aw - xa) & ~31, d0 = x, d1 = x + w;
    int32_t oy = (v->cy >> s) - v->h / 2;
    if (d0 < xa) d0 = xa;
    if (d1 > xa + wd) d1 = xa + wd;
    if (d1 > d0) {
        d0 = xa + ((d0 - xa) & ~31);
        d1 = xa + ((d1 - xa + 31) & ~31);
        for (yy = y; yy < y + h;) {
            int rows = BAND - ((oy + yy) & (BAND - 1));
            if (rows > y + h - yy) rows = y + h - yy;
            { uint32_t t0 = am_ms(); fill_band(v, st, d0, yy, rows, d1 - d0); am_render_t_fill += am_ms() - t0;
              t0 = am_ms(); c2p1x1_8_c5_bm_040(d1 - d0, rows, sx0 + d0, sy0 + yy, chunky, scr->RastPort.BitMap); am_render_t_put += am_ms() - t0; }
            yy += rows;
        }
        CacheClearU();
    } else {
        d0 = d1 = x + w;
    }
    if (x < d0) rect_layered(v, st, x, y, (d0 < x + w ? d0 : x + w) - x, h);
    if (d1 < x + w) { int e = d1 > x ? d1 : x; rect_layered(v, st, e, y, x + w - e, h); }
#endif
}

void am_render_rect(const am_view *v, am_store *st, int x, int y, int w, int h)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > aw) w = aw - x;
    if (y + h > ah) h = ah - y;
    if (w <= 0 || h <= 0) return;
    if (direct_lock()) rect_direct(v, st, x, y, w, h);
    else rect_layered(v, st, x, y, w, h);
    UnlockLayer(win->WLayer);
}

void am_render_all(const am_view *v, am_store *st)
{
    am_render_rect(v, st, 0, 0, aw, ah);
}

void am_render_refresh(const am_view *v, am_store *st)
{
    struct Region *d;
    struct RegionRectangle *rr;
    BeginRefresh(win);
    d = win->WLayer->DamageList;
    if (d)
        for (rr = d->RegionRectangle; rr; rr = rr->Next) {
            int x0 = d->bounds.MinX + rr->bounds.MinX - ax, y0 = d->bounds.MinY + rr->bounds.MinY - ay;
            int x1 = d->bounds.MinX + rr->bounds.MaxX - ax, y1 = d->bounds.MinY + rr->bounds.MaxY - ay;
            am_render_rect(v, st, x0, y0, x1 - x0 + 1, y1 - y0 + 1);
        }
    am_render_attribution();
    EndRefresh(win, TRUE);
}

void am_render_scroll(const am_view *v, am_store *st, int dx, int dy)
{
    uint32_t t0;
    int direct;
    if (!dx && !dy) return;
    direct = direct_lock();
    UnlockLayer(win->WLayer);
    /* Unobscured: redrawing everything from fast RAM beats the blitter, which needs ~250 ms to move
       an 8-bitplane hires area on a stock AGA chip bus. */
    if (direct || dx >= aw || -dx >= aw || dy >= ah || -dy >= ah) { am_render_all(v, st); return; }
    t0 = am_ms();
    ScrollRaster(win->RPort, dx, dy, ax, ay, ax + aw - 1, ay + ah - 1);
    am_render_t_scroll += am_ms() - t0;
    t0 = am_ms();
    if (dx > 0) am_render_rect(v, st, aw - dx, 0, dx, ah);
    else if (dx < 0) am_render_rect(v, st, 0, 0, -dx, ah);
    if (dy > 0) am_render_rect(v, st, 0, ah - dy, aw, dy);
    else if (dy < 0) am_render_rect(v, st, 0, 0, aw, -dy);
    if (win->WLayer->Flags & LAYERREFRESH) am_render_refresh(v, st);
    am_render_t_refresh += am_ms() - t0;
}

void am_render_tile_arrived(const am_view *v, am_store *st, const am_tile_id *id)
{
    int i, s = AM_ZMAX - v->zoom;
    int32_t world = (int32_t)AM_TILE << v->zoom, sx, sy;
    for (i = 0; i < NCOMP; i++) comp[i].valid = 0;
    if (id->z != v->zoom) return;   /* stand-ins built from it are rebuilt the next time they are drawn */
    if (world < aw + AM_TILE) { am_render_all(v, st); return; }
    sx = ((int32_t)id->x * AM_TILE - ((v->cx >> s) - v->w / 2)) & (world - 1);
    if (sx >= aw) sx -= world;
    sy = (int32_t)id->y * AM_TILE - ((v->cy >> s) - v->h / 2);
    am_render_rect(v, st, sx, sy, AM_TILE, AM_TILE);
}

void am_render_status(const char *text)
{
    strncpy(status, text, sizeof status - 1);
    am_render_attribution();
}

void am_render_attribution(void)
{
    /* plain "(c)": the Workbench font may not be Latin-1 (0xA9 is a different letter in ISO-8859-2) */
    static const char osm[] = "(c) OpenStreetMap";
    struct RastPort *rp = win->RPort;
    struct DrawInfo *dri = GetScreenDrawInfo(scr);
    int y = ay + ah, base = y + 2 + rp->TxBaseline, len, tw;
    SetDrMd(rp, JAM1);
    SetAPen(rp, dri ? dri->dri_Pens[BACKGROUNDPEN] : 0);
    RectFill(rp, ax, y, ax + aw - 1, y + sbh - 1);
    SetAPen(rp, dri ? dri->dri_Pens[TEXTPEN] : 1);
    tw = TextLength(rp, (CONST_STRPTR)osm, sizeof osm - 1);
    if (tw + 8 < aw) {
        Move(rp, ax + aw - tw - 4, base);
        Text(rp, (CONST_STRPTR)osm, sizeof osm - 1);
    }
    len = strlen(status);
    while (len > 0 && TextLength(rp, (CONST_STRPTR)status, len) > aw - tw - 16) len--;
    Move(rp, ax + 4, base);
    Text(rp, (CONST_STRPTR)status, len);
    if (dri) FreeScreenDrawInfo(scr, dri);
}

void am_render_set_gpx(const am_gpx *g, int sel_line, int sel_pt)
{
    gpx = g;
    gpx_line = sel_line;
    gpx_pt = sel_pt;
}

void am_render_set_marks(const am_line *measure, const am_wpt *pin)
{
    mark_line = measure;
    mark_pin = pin;
}
