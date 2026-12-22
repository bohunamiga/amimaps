/* GPX overlay drawn into the chunky map buffer before c2p, so scrolling and refresh need nothing extra. */
#ifndef AM_OVERLAY_H
#define AM_OVERLAY_H
#include "core/gpx.h"
#include "core/view.h"

typedef struct { uint8_t trk, rte, wpt, sel, sel_line, outline; } am_overlay_pens;

/* Draws into px (stride bytes per row), which holds map-area pixels x0..x0+w-1, y0..y0+h-1. */
void am_overlay_draw(const am_gpx *g, const am_view *v, int x0, int y0, int w, int h, uint8_t *px, int stride,
                     const am_overlay_pens *pens, int sel_line, int sel_pt);
/* Measurement line (each vertex boxed) and the pin of a found place; either may be NULL. Few points: no cache. */
void am_overlay_marks(const am_view *v, int x0, int y0, int w, int h, uint8_t *px, int stride,
                      const am_line *measure, uint8_t line_pen, const am_wpt *pin, uint8_t pin_pen, uint8_t outline);
void am_overlay_invalidate(void);   /* call after every change of the document */
void am_overlay_free(void);
/* Clips a segment to [0,w) x [0,h); out = x0,y0,x1,y1. Returns 0 when nothing is inside. */
int am_overlay_clip(double x0, double y0, double x1, double y1, int w, int h, int *out);
/* Screen position (map-area px) of a world point: the copy nearest the window centre. */
void am_overlay_screen(const am_view *v, const am_wpt *w, int32_t *sx, int32_t *sy);
/* Nearest point within r px of (sx, sy); returns 1 and sets line/pt. */
int am_overlay_hit(const am_gpx *g, const am_view *v, int sx, int sy, int r, int *line, int *pt);
#endif
