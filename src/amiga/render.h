/* Drawing the map into the window: tiles hold pen numbers, copied in 32-row bands to a chunky
   buffer, then c2p + blit (8-bit screens) or WriteChunkyPixels (other depths). */
#ifndef AM_RENDER_H
#define AM_RENDER_H
#include <intuition/intuition.h>
#include "core/view.h"
#include "core/store.h"
#include "core/palette.h"
#include "core/gpx.h"

extern am_pen_mix am_render_mix[];   /* map index -> pens, for converting arriving tiles */

int  am_render_init(struct Window *w, struct Screen *s);   /* 0 ok */
void am_render_free(void);
void am_render_resize(am_view *v);                         /* map area from the window size; sets v->w, v->h */
int  am_render_inside(int wx, int wy, int *ax, int *ay);   /* window coords -> map-area coords; 1 if inside */
void am_render_rect(const am_view *v, am_store *st, int x, int y, int w, int h); /* map-area coords */
void am_render_all(const am_view *v, am_store *st);
void am_render_scroll(const am_view *v, am_store *st, int dx, int dy);          /* content moves by -dx, -dy */
void am_render_refresh(const am_view *v, am_store *st);    /* IDCMP_REFRESHWINDOW: redraws the damage only */
void am_render_tile_arrived(const am_view *v, am_store *st, const am_tile_id *id);
void am_render_status(const char *text);                   /* status bar, OSM attribution on the right */
void am_render_attribution(void);
/* GPX drawn over the map in every band; NULL for none. sel_* = selected line/point or -1. */
void am_render_set_gpx(const am_gpx *g, int sel_line, int sel_pt);
/* Measurement line and the pin of a found place, drawn over everything; NULL for none. */
void am_render_set_marks(const am_line *measure, const am_wpt *pin);
#endif
