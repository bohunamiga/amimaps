#include <math.h>
#include <stdlib.h>
#include "t.h"
#include "tutil.h"
#include "core/png.h"
#include "core/palette.h"

static double dist(const uint8_t *a, const uint8_t *b)
{
    int r = a[0] - b[0], g = a[1] - b[1], bl = a[2] - b[2];
    return 2.0 * r * r + 4.0 * g * g + 3.0 * bl * bl;
}

void test_pal_nearest_exact(void)
{
    int i;
    T_ASSERT(am_map_ncolors >= 32 && am_map_ncolors <= 64);
    for (i = 0; i < am_map_ncolors; i++) T_EQ_INT(am_pal_nearest(am_map_pal[i]), i);
}

void test_pal_tile_error(void)
{
    static const char *files[] = { "tests/data/osm_12_2287_1348.png", "tests/data/osm_16_36593_21579.png",
                                   "tests/data/osm_6_34_20.png", "tests/data/rgb_12.png" };
    static uint8_t lut[32768], out[65536];
    int k;
    am_pal_build_555(lut);
    for (k = 0; k < 4; k++) {
        long len, i;
        double sum = 0;
        am_png p;
        uint8_t *d = t_read_file(files[k], &len);
        T_ASSERT(d && am_png_decode(d, len, &p) == AM_PNG_OK);
        am_pal_tile_to_map(&p, lut, out);
        for (i = 0; i < 65536; i++) {
            const uint8_t *src = p.indexed ? p.pal[p.pix[i]] : p.pix + i * 3;
            T_ASSERT(out[i] < am_map_ncolors);
            sum += sqrt(dist(src, am_map_pal[out[i]]) / 9.0);
        }
        printf("  %s: mean error %.2f\n", files[k], sum / 65536);
        T_ASSERT(sum / 65536 < 12.0);
        am_png_free(&p);
        free(d);
    }
}

void test_pen_plan_full(void)
{
    uint8_t no[64];
    am_pen_mix mix[64];
    int i;
    memset(no, 0, sizeof no);
    for (i = 0; i < am_map_ncolors; i++) no[i] = (uint8_t)(100 + i);
    am_pal_pen_plan(am_map_pal, no, am_map_ncolors, mix);
    for (i = 0; i < am_map_ncolors; i++) {
        T_EQ_INT(mix[i].a, 100 + i);
        T_EQ_INT(mix[i].thr, 16);
    }
}

void test_pen_plan_16(void)
{
    uint8_t rgb[16][3], no[16];
    am_pen_mix mix[64];
    int i, mixed = 0;
    for (i = 0; i < 16; i++) { rgb[i][0] = rgb[i][1] = rgb[i][2] = (uint8_t)(i * 17); no[i] = (uint8_t)i; }
    am_pal_pen_plan((const uint8_t (*)[3])rgb, no, 16, mix);
    for (i = 0; i < am_map_ncolors; i++) {
        T_ASSERT(mix[i].a < 16 && mix[i].b < 16 && mix[i].thr <= 16);
        if (mix[i].a != mix[i].b && mix[i].thr > 0 && mix[i].thr < 16) mixed++;
    }
    T_ASSERT(mixed > 0);
}

void test_map_to_pens_bayer(void)
{
    static uint8_t map[65536], pens[65536];
    am_pen_mix mix[64];
    long i, a = 0;
    memset(mix, 0, sizeof mix);
    mix[0].a = 5; mix[0].b = 9; mix[0].thr = 8;
    am_pal_map_to_pens(map, mix, pens);
    for (i = 0; i < 65536; i++) {
        T_ASSERT(pens[i] == 5 || pens[i] == 9);
        a += pens[i] == 5;
    }
    T_EQ_INT(a, 32768);
}
