#include <string.h>
#include "core/palette.h"

static const uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

static long dist3(int r, int g, int b, const uint8_t *c)
{
    long dr = r - c[0], dg = g - c[1], db = b - c[2];
    return 2 * dr * dr + 4 * dg * dg + 3 * db * db;
}

static int nearest_rgb(int r, int g, int b)
{
    int i, best = 0;
    long bd = -1;
    for (i = 0; i < am_map_ncolors; i++) {
        long d = dist3(r, g, b, am_map_pal[i]);
        if (bd < 0 || d < bd) { bd = d; best = i; }
    }
    return best;
}

int am_pal_nearest(const uint8_t rgb[3]) { return nearest_rgb(rgb[0], rgb[1], rgb[2]); }

void am_pal_build_555(uint8_t lut[32768])
{
    int i;
    for (i = 0; i < 32768; i++) {
        int r = (i >> 10) & 31, g = (i >> 5) & 31, b = i & 31;
        lut[i] = (uint8_t)nearest_rgb(r << 3 | r >> 2, g << 3 | g >> 2, b << 3 | b >> 2);
    }
}

void am_pal_tile_to_map(const am_png *p, const uint8_t *lut555, uint8_t out[65536])
{
    long i, n = (long)p->w * p->h;
    if (n > 65536) n = 65536;
    if (p->indexed) {
        uint8_t lut[256];
        memset(lut, 0, sizeof lut);
        for (i = 0; i < p->npal; i++) lut[i] = (uint8_t)am_pal_nearest(p->pal[i]);
        for (i = 0; i < n; i++) out[i] = lut[p->pix[i]];
    } else {
        const uint8_t *s = p->pix;
        for (i = 0; i < n; i++, s += 3)
            out[i] = lut555[(s[0] >> 3) << 10 | (s[1] >> 3) << 5 | s[2] >> 3];
    }
}

#define CAND 8

void am_pal_pen_plan(const uint8_t pen_rgb[][3], const uint8_t pen_no[], int npens, am_pen_mix out[])
{
    int c, i, j, t;
    for (c = 0; c < am_map_ncolors; c++) {
        const uint8_t *want = am_map_pal[c];
        int cand[CAND] = { 0 }, nc = 0;
        long cd[CAND], best;
        /* the CAND nearest pens, sorted */
        for (i = 0; i < npens; i++) {
            long d = dist3(pen_rgb[i][0], pen_rgb[i][1], pen_rgb[i][2], want);
            int k;
            if (nc == CAND && d >= cd[CAND - 1]) continue;
            k = nc < CAND ? nc++ : CAND - 1;
            while (k > 0 && cd[k - 1] > d) { cd[k] = cd[k - 1]; cand[k] = cand[k - 1]; k--; }
            cd[k] = d; cand[k] = i;
        }
        out[c].a = out[c].b = pen_no[cand[0]];
        out[c].thr = 16;
        best = cd[0];
        if (best <= AM_PAL_MIX_LIMIT) continue;
        for (i = 0; i < nc; i++)
            for (j = i + 1; j < nc; j++)
                for (t = 1; t < 16; t++) {
                    const uint8_t *pa = pen_rgb[cand[i]], *pb = pen_rgb[cand[j]];
                    long d = dist3((pa[0] * t + pb[0] * (16 - t)) / 16, (pa[1] * t + pb[1] * (16 - t)) / 16,
                                   (pa[2] * t + pb[2] * (16 - t)) / 16, want);
                    if (d < best) {
                        best = d;
                        out[c].a = pen_no[cand[i]]; out[c].b = pen_no[cand[j]]; out[c].thr = (uint8_t)t;
                    }
                }
    }
}

void am_pal_map_to_pens(const uint8_t *map_px, const am_pen_mix mix[], uint8_t *pens_out)
{
    static uint8_t tab[4][4][64];   /* [y&3][x&3][map colour] -> pen */
    int x, y, c, k;
    for (y = 0; y < 4; y++)
        for (k = 0; k < 4; k++)
            for (c = 0; c < am_map_ncolors; c++)
                tab[y][k][c] = bayer[y][k] < mix[c].thr ? mix[c].a : mix[c].b;
    for (y = 0; y < 256; y++) {
        const uint8_t *t0 = tab[y & 3][0], *t1 = tab[y & 3][1], *t2 = tab[y & 3][2], *t3 = tab[y & 3][3];
        const uint8_t *m = map_px + y * 256;
        uint8_t *o = pens_out + y * 256;
        for (x = 0; x < 256; x += 4) {
            o[x] = t0[m[x]]; o[x + 1] = t1[m[x + 1]]; o[x + 2] = t2[m[x + 2]]; o[x + 3] = t3[m[x + 3]];
        }
    }
}
