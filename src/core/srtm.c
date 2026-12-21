#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/srtm.h"
#include "core/platform.h"

#define NROWS 64
#define VOID_SAMPLE (-32768)

typedef struct { int key_lat, key_lon, row; int16_t *v; unsigned age; } row_slot;

struct am_srtm {
    char dir[256];
    am_file *f;
    int lat0, lon0, open_tried;   /* tile of f */
    int size;                     /* samples per row, 0 if the tile has no file */
    row_slot rows[NROWS];
    unsigned clock;
};

am_srtm *am_srtm_open(const char *dir)
{
    am_srtm *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    strncpy(s->dir, dir, sizeof s->dir - 1);
    s->lat0 = s->lon0 = 9999;
    return s;
}

void am_srtm_close(am_srtm *s)
{
    int i;
    if (!s) return;
    if (s->f) am_fclose(s->f);
    for (i = 0; i < NROWS; i++) free(s->rows[i].v);
    free(s);
}

static void tile_name(const am_srtm *s, int lat0, int lon0, int lower, char *out, int max)
{
    size_t n = strlen(s->dir);
    const char *sep = n && s->dir[n - 1] != '/' && s->dir[n - 1] != ':' ? "/" : "";
    snprintf(out, max, "%s%s%c%02d%c%03d.%s", s->dir, sep,
             lower ? (lat0 >= 0 ? 'n' : 's') : (lat0 >= 0 ? 'N' : 'S'), abs(lat0),
             lower ? (lon0 >= 0 ? 'e' : 'w') : (lon0 >= 0 ? 'E' : 'W'), abs(lon0), lower ? "hgt" : "hgt");
}

/* Makes (lat0, lon0) the open tile. Returns the samples per row or 0. */
static int use_tile(am_srtm *s, int lat0, int lon0)
{
    char path[300];
    long len;
    int lower;
    if (s->lat0 == lat0 && s->lon0 == lon0) return s->size;
    if (s->f) am_fclose(s->f);
    s->f = NULL;
    s->lat0 = lat0;
    s->lon0 = lon0;
    s->size = 0;
    for (lower = 0; lower < 2 && !s->f; lower++) {
        tile_name(s, lat0, lon0, lower, path, sizeof path);
        s->f = am_fopen(path, 0);
    }
    if (!s->f) return 0;
    len = am_fsize(s->f);
    if (len == 3601L * 3601 * 2) s->size = 3601;
    else if (len == 1201L * 1201 * 2) s->size = 1201;
    else { am_fclose(s->f); s->f = NULL; }
    return s->size;
}

static const int16_t *get_row(am_srtm *s, int row)
{
    row_slot *slot = NULL, *oldest = &s->rows[0];
    int i;
    s->clock++;
    for (i = 0; i < NROWS; i++) {
        row_slot *r = &s->rows[i];
        if (r->v && r->key_lat == s->lat0 && r->key_lon == s->lon0 && r->row == row) { r->age = s->clock; return r->v; }
        if (!r->v || r->age < oldest->age) oldest = r;
    }
    slot = oldest;
    if (!slot->v || slot->key_lat == 9999) {
        free(slot->v);
        slot->v = malloc(3601 * sizeof(int16_t));
        if (!slot->v) return NULL;
    }
    slot->key_lat = 9999;   /* invalid until read */
    {
        unsigned char *b = (unsigned char *)slot->v;
        if (am_fseek(s->f, (long)row * s->size * 2) || am_fread(s->f, b, (long)s->size * 2) != (long)s->size * 2) return NULL;
        for (i = s->size - 1; i >= 0; i--) slot->v[i] = (int16_t)(b[2 * i] << 8 | b[2 * i + 1]);
    }
    slot->key_lat = s->lat0;
    slot->key_lon = s->lon0;
    slot->row = row;
    slot->age = s->clock;
    return slot->v;
}

int am_srtm_ele(am_srtm *s, double lat, double lon, double *ele)
{
    int lat0 = (int)floor(lat), lon0 = (int)floor(lon), n, r0, c0, r1, c1;
    double fr, fc, v00, v01, v10, v11;
    const int16_t *a, *b;
    if (!s || lat < -60 || lat >= 61 || lon < -180 || lon >= 180) return 0;
    n = use_tile(s, lat0, lon0);
    if (!n) return 0;
    fr = (lat0 + 1 - lat) * (n - 1);
    fc = (lon - lon0) * (n - 1);
    r0 = (int)fr; c0 = (int)fc;
    if (r0 > n - 1) r0 = n - 1;
    if (c0 > n - 1) c0 = n - 1;
    r1 = r0 < n - 1 ? r0 + 1 : r0;
    c1 = c0 < n - 1 ? c0 + 1 : c0;
    fr -= r0; fc -= c0;
    a = get_row(s, r0);
    if (!a) return 0;
    v00 = a[c0]; v01 = a[c1];
    b = get_row(s, r1);       /* may evict a's slot only when NROWS < 2 */
    if (!b) return 0;
    v10 = b[c0]; v11 = b[c1];
    if (v00 == VOID_SAMPLE || v01 == VOID_SAMPLE || v10 == VOID_SAMPLE || v11 == VOID_SAMPLE) return 0;
    *ele = (v00 * (1 - fc) + v01 * fc) * (1 - fr) + (v10 * (1 - fc) + v11 * fc) * fr;
    return 1;
}

int am_srtm_fill(am_srtm *s, const am_line *l, int overwrite, double *ele_out, uint8_t *has_out)
{
    int i, filled = 0;
    for (i = 0; i < l->n; i++) {
        const am_pt *p = &l->pts[i];
        double e;
        has_out[i] = (p->flags & AM_PT_ELE) != 0;
        ele_out[i] = p->ele;
        if (has_out[i] && !overwrite) continue;
        if (am_srtm_ele(s, p->lat, p->lon, &e)) { ele_out[i] = e; has_out[i] = 1; filled++; }
    }
    return filled;
}
