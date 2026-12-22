#include <stdlib.h>
#include <math.h>
#include "t.h"
#include "tutil.h"
#include "core/gpx.h"

typedef struct { char *p; int n, cap; } sbuf;

static int sb_out(void *ctx, const char *s, int n)
{
    sbuf *b = ctx;
    if (b->n + n + 1 > b->cap) {
        b->cap = (b->n + n + 1) * 2;
        b->p = realloc(b->p, b->cap);
    }
    memcpy(b->p + b->n, s, n);
    b->n += n;
    b->p[b->n] = 0;
    return 0;
}

static int load(am_gpx *g, const char *path)
{
    long len;
    char err[80];
    char *buf = (char *)t_read_file(path, &len);
    int rc;
    if (!buf) return -1;
    rc = am_gpx_read(g, buf, len, err, sizeof err);
    if (rc) printf("  %s: %s\n", path, err);
    free(buf);
    return rc;
}

void test_gpx_read_basic(void)
{
    am_gpx g;
    int w;
    am_gpx_init(&g);
    T_EQ_INT(load(&g, "tests/data/route_wpt.gpx"), 0);
    w = am_gpx_wpt_line(&g, 0);
    T_ASSERT(w >= 0);
    T_EQ_INT(g.lines[w].n, 2);
    T_ASSERT(strcmp(am_gpx_s(&g, g.lines[w].pts[0].name), "A") == 0);
    T_ASSERT(strcmp(am_gpx_s(&g, g.lines[w].pts[0].desc), "pierwszy") == 0);
    T_EQ_INT(g.n, 4);                     /* wpt, rte, 2 trksegs */
    T_EQ_INT(g.lines[1].kind, AM_LINE_RTE);
    T_EQ_INT(g.lines[1].n, 3);
    T_ASSERT(strcmp(am_gpx_s(&g, g.lines[1].name), "Trasa") == 0);
    T_EQ_INT(g.lines[2].kind, AM_LINE_TRK);
    T_EQ_INT(g.lines[2].group, g.lines[3].group);
    T_EQ_INT(g.lines[2].n, 2);
    T_EQ_INT(g.lines[3].n, 1);
    T_EQ_INT(am_gpx_count(&g), 8);
    am_gpx_free(&g);
}

static int count(const char *hay, const char *needle)
{
    int n = 0;
    const char *p = hay;
    while ((p = strstr(p, needle)) != NULL) { n++; p++; }
    return n;
}

void test_gpx_roundtrip_garmin(void)
{
    am_gpx a, b;
    sbuf s = { 0, 0, 0 };
    char err[80];
    int i;
    am_gpx_init(&a);
    am_gpx_init(&b);
    T_EQ_INT(load(&a, "tests/data/garmin.gpx"), 0);
    T_EQ_INT(am_gpx_write(&a, sb_out, &s), 0);
    T_EQ_INT(am_gpx_read(&b, s.p, s.n, err, sizeof err), 0);
    T_EQ_INT(a.n, b.n);
    for (i = 0; i < a.n; i++) {
        int j;
        T_EQ_INT(a.lines[i].n, b.lines[i].n);
        for (j = 0; j < a.lines[i].n; j++) {
            const am_pt *p = &a.lines[i].pts[j], *q = &b.lines[i].pts[j];
            T_ASSERT(p->lat == q->lat && p->lon == q->lon && p->ele == q->ele);
            T_EQ_INT(p->time, q->time);
            T_EQ_INT(p->flags, q->flags);
            T_ASSERT(strcmp(am_gpx_s(&a, p->raw), am_gpx_s(&b, q->raw)) == 0);
        }
    }
    T_EQ_INT(count(s.p, "<gpxtpx:TrackPointExtension><gpxtpx:hr>121</gpxtpx:hr><gpxtpx:cad>80</gpxtpx:cad></gpxtpx:TrackPointExtension>"), 1);
    T_EQ_INT(count(s.p, "<gpxtpx:TrackPointExtension><gpxtpx:hr>125</gpxtpx:hr></gpxtpx:TrackPointExtension>"), 1);
    T_EQ_INT(count(s.p, "<gpxx:DisplayColor>Red</gpxx:DisplayColor>"), 1);
    T_EQ_INT(count(s.p, "<metadata><link href=\"http://www.garmin.com\">"), 1);
    T_EQ_INT(count(s.p, "<gpxx:Note>tail</gpxx:Note>"), 1);
    T_EQ_INT(count(s.p, "xmlns:gpxtpx=\"http://www.garmin.com/xmlschemas/TrackPointExtension/v1\""), 1);
    T_EQ_INT(count(s.p, "<sym>Flag, Blue</sym>"), 1);
    T_EQ_INT(count(s.p, "<cmt>komentarz</cmt>"), 1);
    T_EQ_INT(count(s.p, "lat=\"52.230100456\" lon=\"21.012900123\""), 1);
    T_EQ_INT(count(s.p, "version=\"1.1\""), 1);
    am_gpx_free(&a);
    am_gpx_free(&b);
    free(s.p);
}

void test_gpx_entities(void)
{
    am_gpx g;
    sbuf s = { 0, 0, 0 };
    int w;
    am_gpx_init(&g);
    T_EQ_INT(load(&g, "tests/data/garmin.gpx"), 0);
    w = am_gpx_wpt_line(&g, 0);
    T_ASSERT(strcmp(am_gpx_s(&g, g.lines[w].pts[0].name), "Start & meta") == 0);
    T_ASSERT(strcmp(am_gpx_s(&g, g.lines[w].pts[0].desc), "Pałac <Kultury>") == 0);
    T_EQ_INT(am_gpx_write(&g, sb_out, &s), 0);
    T_EQ_INT(count(s.p, "<name>Start &amp; meta</name>"), 1);
    T_EQ_INT(count(s.p, "<desc>Pałac &lt;Kultury&gt;</desc>"), 1);
    am_gpx_free(&g);
    free(s.p);
}

void test_gpx_truncated(void)
{
    am_gpx g;
    long len;
    char err[80];
    char *buf = (char *)t_read_file("tests/data/garmin.gpx", &len);
    T_ASSERT(buf);
    am_gpx_init(&g);
    T_ASSERT(am_gpx_read(&g, buf, len / 2, err, sizeof err) != 0);
    T_EQ_INT(am_gpx_count(&g), 0);
    T_EQ_INT(g.n, 0);
    T_ASSERT(err[0] != 0);
    free(buf);
    am_gpx_free(&g);
}

void test_gpx_not_gpx(void)
{
    am_gpx g;
    char err[80];
    static const char html[] = "<html><body><p>x</p></body></html>";
    static const char bin[] = "\x89PNG\r\n\x1a\n\0\0\0\rIHDR";
    am_gpx_init(&g);
    T_ASSERT(am_gpx_read(&g, html, sizeof html - 1, err, sizeof err) != 0);
    T_ASSERT(am_gpx_read(&g, bin, sizeof bin - 1, err, sizeof err) != 0);
    T_ASSERT(am_gpx_read(&g, "", 0, err, sizeof err) != 0);
    T_EQ_INT(g.n, 0);
    am_gpx_free(&g);
}

void test_gpx_too_many(void)
{
    am_gpx g;
    char err[80];
    static const char pt[] = "<trkpt lat=\"1\" lon=\"1\"/>";
    int n = AM_GPX_MAX_POINTS + 1, i;
    long len = 0;
    char *buf = malloc((size_t)n * (sizeof pt - 1) + 200);
    T_ASSERT(buf);
    len += sprintf(buf, "<gpx version=\"1.1\"><trk><trkseg>");
    for (i = 0; i < n; i++) { memcpy(buf + len, pt, sizeof pt - 1); len += sizeof pt - 1; }
    len += sprintf(buf + len, "</trkseg></trk></gpx>");
    am_gpx_init(&g);
    T_ASSERT(am_gpx_read(&g, buf, len, err, sizeof err) != 0);
    T_ASSERT(strstr(err, "too many") != NULL);
    T_EQ_INT(g.n, 0);
    /* exactly the limit loads */
    len -= sizeof pt - 1 + strlen("</trkseg></trk></gpx>");
    len += sprintf(buf + len, "</trkseg></trk></gpx>");
    T_EQ_INT(am_gpx_read(&g, buf, len, err, sizeof err), 0);
    T_EQ_INT(am_gpx_count(&g), AM_GPX_MAX_POINTS);
    am_gpx_free(&g);
    free(buf);
}

void test_gpx_time(void)
{
    char s[21];
    T_EQ_INT(am_gpx_parse_time("1970-01-01T00:00:00Z"), 0);
    T_EQ_INT(am_gpx_parse_time("2026-08-01T06:12:03Z"), 1785564723LL);
    T_EQ_INT(am_gpx_parse_time("2026-08-01T06:12:03.123Z"), 1785564723LL);
    T_EQ_INT(am_gpx_parse_time("2026-08-01T08:12:03+02:00"), 1785564723LL);
    T_EQ_INT(am_gpx_parse_time("2026-08-01T06:12:03"), 1785564723LL);
    T_ASSERT(am_gpx_parse_time("yesterday") == INT64_MIN);
    am_gpx_format_time(1785564723LL, s);
    T_ASSERT(strcmp(s, "2026-08-01T06:12:03Z") == 0);
}

void test_gpx_long_desc(void)
{
    static char buf[4096], out[8192];
    char err[80], d[1501];
    am_gpx g;
    int n;
    memset(d, 'x', 1500);
    d[1500] = 0;
    snprintf(buf, sizeof buf, "<gpx version=\"1.1\"><wpt lat=\"1\" lon=\"2\"><desc>%s</desc></wpt></gpx>", d);
    am_gpx_init(&g);
    T_EQ_INT(am_gpx_read(&g, buf, (long)strlen(buf), err, sizeof err), 0);
    n = (int)strlen(am_gpx_s(&g, g.lines[0].pts[0].desc));
    T_EQ_INT(n, 1500);
    (void)out;
    am_gpx_free(&g);
}
