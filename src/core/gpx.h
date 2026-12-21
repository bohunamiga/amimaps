/* GPX 1.1 document model: points in arrays per line, strings and unknown XML in one pool. */
#ifndef AM_GPX_H
#define AM_GPX_H
#include <stdint.h>
#include "core/geo.h"

enum { AM_LINE_TRK, AM_LINE_RTE, AM_LINE_WPT };   /* waypoints are one line of kind WPT */
enum { AM_PT_ELE = 1, AM_PT_TIME = 2 };

typedef struct {
    double lat, lon, ele;
    int64_t time;            /* seconds since 1970 UTC, valid with AM_PT_TIME */
    am_wpt w;                /* world pixel, kept in step with lat/lon */
    uint32_t name, desc;     /* pool offsets, 0 = none */
    uint32_t raw;            /* unknown child XML of the point, verbatim */
    uint8_t flags;
} am_pt;

typedef struct {
    int kind;
    int group;               /* TRK lines with one group are the trksegs of one <trk> */
    uint32_t name;           /* trk/rte name */
    uint32_t raw_head;       /* unknown children of trk/rte (desc, type, extensions...) */
    uint32_t raw_seg;        /* unknown children of trkseg */
    am_pt *pts;
    int n, cap;
} am_line;

typedef struct {
    am_line *lines;
    int n, cap;
    char *pool;
    uint32_t pool_n, pool_cap;
    uint32_t raw_root;       /* xmlns:* and xsi:schemaLocation attributes of <gpx> */
    uint32_t raw_meta;       /* whole <metadata> element */
    uint32_t raw_tail;       /* unknown gpx-level elements (extensions) */
    int next_group;
} am_gpx;

#define AM_GPX_MAX_POINTS 100000

void am_gpx_init(am_gpx *g);
void am_gpx_free(am_gpx *g);                           /* leaves g empty and usable */
uint32_t am_gpx_str(am_gpx *g, const char *s, int n); /* n < 0: strlen; returns offset > 0, 0 for empty or no memory */
const char *am_gpx_s(const am_gpx *g, uint32_t off);   /* "" for 0 */
int am_gpx_line_new(am_gpx *g, int kind, int group);   /* index or -1 */
void am_gpx_line_remove(am_gpx *g, int line);
int am_gpx_line_insert(am_gpx *g, int at, const am_line *l); /* takes ownership of l->pts; 0 / -1 */
int am_gpx_pts_replace(am_gpx *g, int line, int at, int del, const am_pt *ins, int nins); /* 0 / -1 no memory */
void am_gpx_pt_set(am_pt *p, double lat, double lon);  /* sets lat/lon and world pixel */
int am_gpx_count(const am_gpx *g);
int am_gpx_wpt_line(am_gpx *g, int create);            /* index of the waypoint line, -1 if none */

int am_gpx_read(am_gpx *g, const char *buf, long len, char *err, int errmax); /* 0 ok; on error g is empty */
typedef int (*am_gpx_out)(void *ctx, const char *s, int n);                  /* returns 0 ok */
int am_gpx_write(const am_gpx *g, am_gpx_out out, void *ctx);
int64_t am_gpx_parse_time(const char *s);   /* ISO 8601 -> UTC seconds, INT64_MIN if invalid */
void am_gpx_format_time(int64_t t, char out[21]);
#endif
