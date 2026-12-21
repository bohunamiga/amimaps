/* Fixed map palette, colour conversion and pen planning (with ordered dithering). */
#ifndef AM_PALETTE_H
#define AM_PALETTE_H
#include <stdint.h>
#include "core/png.h"

extern const uint8_t am_map_pal[][3];
extern const int am_map_ncolors;          /* 32..64 */

#define AM_PAL_MIX_LIMIT 300              /* single pen is good enough below this distance */

int  am_pal_nearest(const uint8_t rgb[3]);            /* distance 2*dR^2 + 4*dG^2 + 3*dB^2 */
void am_pal_build_555(uint8_t lut[32768]);            /* RGB555 -> map index (only needed for RGB tiles) */
void am_pal_tile_to_map(const am_png *p, const uint8_t *lut555, uint8_t out[65536]);

typedef struct { uint8_t a, b, thr; } am_pen_mix;     /* pen a where bayer4x4[y&3][x&3] < thr, else b */
void am_pal_pen_plan(const uint8_t pen_rgb[][3], const uint8_t pen_no[], int npens, am_pen_mix out[]);
void am_pal_map_to_pens(const uint8_t *map_px, const am_pen_mix mix[], uint8_t *pens_out); /* 256x256 */
#endif
