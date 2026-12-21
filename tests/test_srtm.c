#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "t.h"
#include "core/srtm.h"
#include "core/platform.h"

#define DIR "build/srtm_test"
#define S 1201

/* Writes N52E021.hgt with value(row, col) = row + col and one void sample at (600, 600) when void_mid. */
static void write_tile(int void_mid)
{
    FILE *f;
    static unsigned char row[S * 2];
    int r, c;
    am_mkdir("build");
    am_mkdir(DIR);
    f = fopen(DIR "/N52E021.hgt", "wb");
    for (r = 0; r < S; r++) {
        for (c = 0; c < S; c++) {
            int v = void_mid && r == 600 && c == 600 ? -32768 : r + c;
            row[2 * c] = (unsigned char)((v >> 8) & 255);
            row[2 * c + 1] = (unsigned char)(v & 255);
        }
        fwrite(row, 1, sizeof row, f);
    }
    fclose(f);
}

void test_srtm_interp(void)
{
    am_srtm *s;
    double e;
    write_tile(0);
    s = am_srtm_open(DIR);
    T_ASSERT(s);
    T_EQ_INT(am_srtm_ele(s, 52.5, 21.5, &e), 1);
    T_ASSERT(fabs(e - 1200) < 1e-6);
    T_EQ_INT(am_srtm_ele(s, 53 - 600.5 / 1200, 21 + 600.25 / 1200, &e), 1);
    T_ASSERT(fabs(e - 1200.75) < 1e-6);
    am_srtm_close(s);
}

void test_srtm_void(void)
{
    am_srtm *s;
    double e = -1;
    write_tile(1);
    s = am_srtm_open(DIR);
    T_EQ_INT(am_srtm_ele(s, 52.5, 21.5, &e), 0);
    T_EQ_INT(am_srtm_ele(s, 52.25, 21.25, &e), 1);
    am_srtm_close(s);
}

void test_srtm_missing(void)
{
    am_srtm *s = am_srtm_open(DIR);
    am_srtm *t = am_srtm_open("build/no_such_dir");
    double e;
    T_EQ_INT(am_srtm_ele(s, 10.5, 10.5, &e), 0);
    T_EQ_INT(am_srtm_ele(t, 52.5, 21.5, &e), 0);
    T_EQ_INT(am_srtm_ele(s, -10.5, -10.5, &e), 0);
    am_srtm_close(s);
    am_srtm_close(t);
}

void test_srtm_edge(void)
{
    am_srtm *s;
    double e;
    write_tile(0);
    s = am_srtm_open(DIR);
    T_EQ_INT(am_srtm_ele(s, 52.0, 21.0, &e), 1);     /* south-west corner: row 1200, col 0 */
    T_ASSERT(fabs(e - 1200) < 1e-6);
    T_EQ_INT(am_srtm_ele(s, 52.999999999, 21.999999999, &e), 1);
    am_srtm_close(s);
}

void test_srtm_fill_keep(void)
{
    am_srtm *s;
    am_pt p[3];
    am_line l;
    double ele[3];
    uint8_t has[3];
    write_tile(0);
    s = am_srtm_open(DIR);
    memset(p, 0, sizeof p);
    am_gpx_pt_set(&p[0], 52.5, 21.5);
    am_gpx_pt_set(&p[1], 52.5, 21.5); p[1].ele = 7; p[1].flags = AM_PT_ELE;
    am_gpx_pt_set(&p[2], 10.5, 10.5);
    memset(&l, 0, sizeof l);
    l.pts = p;
    l.n = 3;
    T_EQ_INT(am_srtm_fill(s, &l, 0, ele, has), 1);
    T_ASSERT(has[0] && fabs(ele[0] - 1200) < 1e-6);
    T_ASSERT(has[1] && ele[1] == 7);
    T_EQ_INT(has[2], 0);
    T_EQ_INT(am_srtm_fill(s, &l, 1, ele, has), 2);
    T_ASSERT(fabs(ele[1] - 1200) < 1e-6);
    am_srtm_close(s);
}
