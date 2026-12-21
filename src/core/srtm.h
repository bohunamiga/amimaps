/* Elevations from SRTM HGT files (SRTM1 3601x3601, SRTM3 1201x1201, big-endian int16). */
#ifndef AM_SRTM_H
#define AM_SRTM_H
#include "core/gpx.h"

typedef struct am_srtm am_srtm;

am_srtm *am_srtm_open(const char *dir);      /* NULL only when out of memory */
void am_srtm_close(am_srtm *s);
int am_srtm_ele(am_srtm *s, double lat, double lon, double *ele);   /* 1 ok, 0 no file or void */
/* Elevations for every point of l: kept when present unless overwrite. Returns points filled from SRTM. */
int am_srtm_fill(am_srtm *s, const am_line *l, int overwrite, double *ele_out, uint8_t *has_out);
#endif
