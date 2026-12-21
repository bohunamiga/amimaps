/* Map view: centre, zoom, window size; which tiles it needs. Integer maths only. */
#ifndef AM_VIEW_H
#define AM_VIEW_H
#include "core/geo.h"

typedef struct { int32_t cx, cy; int zoom; int w, h; } am_view; /* centre in world px at AM_ZMAX; window in screen px */

void am_view_pan(am_view *v, int dx, int dy);   /* screen px; x wraps, y clamped (centred when world < window) */
void am_view_zoom_at(am_view *v, int zoom, int sx, int sy); /* zoom clamped 0..AM_ZMAX; point under (sx,sy) stays */
void am_view_screen_to_world(const am_view *v, int sx, int sy, am_wpt *out);
int am_view_wanted(const am_view *v, int rings, am_tile_id *out, int max);
int am_view_grid9(const am_view *v, am_tile_id out[81]);
#endif
