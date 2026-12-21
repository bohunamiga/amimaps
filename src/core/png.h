/* Minimal PNG decoder (zlib inflate). Keeps palette images as indices for speed. */
#ifndef AM_PNG_H
#define AM_PNG_H
#include <stdint.h>

typedef struct {
    int w, h;
    int indexed;            /* 1: pix = w*h palette indices; 0: pix = w*h*3 RGB */
    int npal;
    uint8_t pal[256][3];
    uint8_t *pix;
} am_png;

#define AM_PNG_OK       0
#define AM_PNG_EFORMAT -1   /* not PNG, truncated or corrupt */
#define AM_PNG_EUNSUP  -2   /* interlaced or 16-bit */
#define AM_PNG_ENOMEM  -3

int am_png_decode(const uint8_t *data, long len, am_png *out); /* colour types 0, 2, 3, 6; alpha over white */
void am_png_free(am_png *p);
#endif
