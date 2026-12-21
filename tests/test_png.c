#include <stdlib.h>
#include "t.h"
#include "tutil.h"
#include "core/png.h"

/* Decodes tests/data/<name>.png and compares the RGB result with <name>.rgb (Pillow), max difference tol. */
static int check(const char *name, int tol, int want_indexed)
{
    char path[256];
    long len, rlen, i;
    uint8_t *png, *rgb;
    am_png p;
    int ok = 1;
    snprintf(path, sizeof path, "tests/data/%s.png", name);
    png = t_read_file(path, &len);
    snprintf(path, sizeof path, "tests/data/%s.rgb", name);
    rgb = t_read_file(path, &rlen);
    if (!png || !rgb || rlen != 256 * 256 * 3) { printf("  missing fixture %s\n", name); return 0; }
    if (am_png_decode(png, len, &p) != AM_PNG_OK) { printf("  decode failed %s\n", name); free(png); free(rgb); return 0; }
    if (p.w != 256 || p.h != 256 || p.indexed != want_indexed) ok = 0;
    for (i = 0; ok && i < 256 * 256; i++) {
        const uint8_t *c = p.indexed ? p.pal[p.pix[i]] : p.pix + i * 3;
        int k;
        for (k = 0; k < 3; k++)
            if (abs((int)c[k] - (int)rgb[i * 3 + k]) > tol) { printf("  %s: pixel %ld differs\n", name, i); ok = 0; break; }
    }
    am_png_free(&p);
    free(png);
    free(rgb);
    return ok;
}

void test_png_osm_tiles(void)
{
    T_ASSERT(check("osm_12_2287_1348", 0, 1));
    T_ASSERT(check("osm_16_36593_21579", 0, 1));
    T_ASSERT(check("osm_6_34_20", 0, 1));
}

void test_png_other_formats(void)
{
    T_ASSERT(check("pal4_12", 0, 1));
    T_ASSERT(check("rgb_12", 0, 0));
    T_ASSERT(check("gray_12", 0, 0));
    T_ASSERT(check("rgba_12", 1, 0));
}

void test_png_truncated(void)
{
    long len;
    am_png p;
    uint8_t *png = t_read_file("tests/data/osm_12_2287_1348.png", &len);
    T_ASSERT(png != NULL);
    T_EQ_INT(am_png_decode(png, len / 2, &p), AM_PNG_EFORMAT);
    T_EQ_INT(am_png_decode(png, 20, &p), AM_PNG_EFORMAT);
    free(png);
}

void test_png_not_png(void)
{
    static const uint8_t html[] = "<html><body>429 Too Many Requests</body></html>";
    am_png p;
    T_EQ_INT(am_png_decode(html, sizeof html - 1, &p), AM_PNG_EFORMAT);
}

void test_png_interlaced(void)
{
    long len;
    am_png p;
    uint8_t *png = t_read_file("tests/data/osm_12_2287_1348.png", &len);
    T_ASSERT(png != NULL);
    png[8 + 8 + 12] = 1;   /* IHDR interlace byte (CRC is not checked) */
    T_EQ_INT(am_png_decode(png, len, &p), AM_PNG_EUNSUP);
    free(png);
}
