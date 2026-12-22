/* GPX 1.1 reader and writer. Unknown elements are kept verbatim (see gpx.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/gpx.h"
#include "core/xml.h"
#include "core/version.h"

/* ---- growable byte buffer for raw XML ---- */

typedef struct { char *p; int n, cap; int oom; } rbuf;

static void rb_add(rbuf *b, const char *s, int n)
{
    if (n <= 0 || b->oom) return;
    if (b->n + n > b->cap) {
        int cap = b->cap ? b->cap : 256;
        char *p;
        while (cap < b->n + n) cap *= 2;
        p = realloc(b->p, cap);
        if (!p) { b->oom = 1; return; }
        b->p = p;
        b->cap = cap;
    }
    memcpy(b->p + b->n, s, n);
    b->n += n;
}

typedef struct {
    am_xml x;
    am_gpx *g;
    const char *err;
    int npts;
} reader;

static int fail(reader *r, const char *msg)
{
    if (!r->err) r->err = msg;
    return -1;
}

static uint32_t rb_store(reader *r, rbuf *b)
{
    uint32_t off = 0;
    if (b->oom) fail(r, "out of memory");
    else if (b->n) {
        off = am_gpx_str(r->g, b->p, b->n);
        if (!off) fail(r, "out of memory");
    }
    free(b->p);
    b->p = NULL;
    b->n = b->cap = 0;
    return off;
}

/* Skips the element opened by t; returns the end of its closing tag or NULL. */
static const char *skip(reader *r, const am_xml_tok *t)
{
    am_xml_tok u;
    int target = r->x.depth - 1;
    if (t->kind == AM_XML_EMPTY) return t->stop;
    for (;;) {
        am_xml_kind k = am_xml_next(&r->x, &u);
        if (k == AM_XML_END || k == AM_XML_ERROR) { fail(r, "file is truncated or damaged"); return NULL; }
        if (k == AM_XML_CLOSE && r->x.depth == target) return u.stop;
    }
}

/* Reads the text content of the element opened by t (entities and CDATA resolved, trimmed). */
static int read_text(reader *r, const am_xml_tok *t, char *out, int max)
{
    am_xml_tok u;
    int n = 0, target = r->x.depth - 1;
    out[0] = 0;
    if (t->kind == AM_XML_EMPTY) return 0;
    for (;;) {
        am_xml_kind k = am_xml_next(&r->x, &u);
        if (k == AM_XML_END || k == AM_XML_ERROR) return fail(r, "file is truncated or damaged");
        if (k == AM_XML_CLOSE && r->x.depth == target) break;
        if (k == AM_XML_TEXT && r->x.depth == target + 1)
            n += am_xml_unescape(u.start, (int)(u.stop - u.start), out + n, max - n);
        else if (k == AM_XML_OTHER && u.stop - u.start >= 12 && memcmp(u.start, "<![CDATA[", 9) == 0) {
            int len = (int)(u.stop - u.start) - 12;
            if (len > max - 1 - n) len = max - 1 - n;
            memcpy(out + n, u.start + 9, len);
            n += len;
            out[n] = 0;
        }
    }
    while (n > 0 && (out[n - 1] == ' ' || out[n - 1] == '\n' || out[n - 1] == '\r' || out[n - 1] == '\t')) out[--n] = 0;
    {
        int s = 0;
        while (out[s] == ' ' || out[s] == '\n' || out[s] == '\r' || out[s] == '\t') s++;
        if (s) memmove(out, out + s, n - s + 1), n -= s;
    }
    return n;
}

/* Like read_text, into a buffer as large as the element needs (names and descriptions have no limit).
   Returns NULL on a damaged file or without memory; the caller frees. */
static char *read_text_alloc(reader *r, const am_xml_tok *t)
{
    am_xml save = r->x;
    am_xml_tok u;
    long need = 1;
    int target = r->x.depth - 1;
    char *buf;
    if (t->kind != AM_XML_EMPTY)
        for (;;) {   /* first pass: the text can only shrink when entities are decoded */
            am_xml_kind k = am_xml_next(&r->x, &u);
            if (k == AM_XML_END || k == AM_XML_ERROR) break;
            if (k == AM_XML_CLOSE && r->x.depth == target) break;
            if (k == AM_XML_TEXT || k == AM_XML_OTHER) need += (long)(u.stop - u.start);
        }
    r->x = save;
    buf = malloc(need);
    if (!buf) { fail(r, "not enough memory"); return NULL; }
    if (read_text(r, t, buf, (int)need) < 0) { free(buf); return NULL; }
    return buf;
}

static int parse_double(const char *s, double *v)
{
    char *end;
    if (!*s) return 0;
    *v = strtod(s, &end);
    while (*end == ' ') end++;
    return *end == 0;
}

static int parse_point(reader *r, const am_xml_tok *t, am_pt *p)
{
    char v[1024];
    double lat, lon;
    rbuf raw = { 0, 0, 0, 0 };
    am_xml_tok u;
    int target;
    memset(p, 0, sizeof *p);
    if (am_xml_attr(t, "lat", v, sizeof v) < 0 || !parse_double(v, &lat) ||
        am_xml_attr(t, "lon", v, sizeof v) < 0 || !parse_double(v, &lon))
        return fail(r, "point without valid lat/lon");
    if (lat < -90 || lat > 90 || lon < -180 || lon > 180) return fail(r, "point coordinates out of range");
    am_gpx_pt_set(p, lat, lon);
    if (++r->npts > AM_GPX_MAX_POINTS) return fail(r, "too many points (limit 100000)");
    if (t->kind == AM_XML_EMPTY) return 0;
    target = r->x.depth - 1;
    for (;;) {
        am_xml_kind k = am_xml_next(&r->x, &u);
        if (k == AM_XML_END || k == AM_XML_ERROR) { free(raw.p); return fail(r, "file is truncated or damaged"); }
        if (k == AM_XML_CLOSE && r->x.depth == target) break;
        if (k == AM_XML_OPEN || k == AM_XML_EMPTY) {
            const char *start = u.start;
            int known = 1;
            if (am_xml_local_is(&u, "ele")) {
                if (read_text(r, &u, v, sizeof v) < 0) break;
                if (parse_double(v, &p->ele)) p->flags |= AM_PT_ELE; else known = 0;
            } else if (am_xml_local_is(&u, "time")) {
                if (read_text(r, &u, v, sizeof v) < 0) break;
                p->time = am_gpx_parse_time(v);
                if (p->time != INT64_MIN) p->flags |= AM_PT_TIME; else known = 0, p->time = 0;
            } else if (am_xml_local_is(&u, "name") || am_xml_local_is(&u, "desc")) {
                int is_name = am_xml_local_is(&u, "name");
                char *txt = read_text_alloc(r, &u);
                if (!txt) break;
                if (is_name) p->name = am_gpx_str(r->g, txt, -1); else p->desc = am_gpx_str(r->g, txt, -1);
                free(txt);
            } else {
                const char *end = skip(r, &u);
                if (!end) break;
                rb_add(&raw, start, (int)(end - start));
                continue;
            }
            if (!known) rb_add(&raw, start, (int)(r->x.p - start));   /* unreadable value: keep it verbatim */
        } else if (k == AM_XML_OTHER) rb_add(&raw, u.start, (int)(u.stop - u.start));
    }
    p->raw = rb_store(r, &raw);
    return r->err ? -1 : 0;
}

static int add_point(reader *r, int line, const am_pt *p)
{
    if (am_gpx_pts_replace(r->g, line, r->g->lines[line].n, 0, p, 1)) return fail(r, "out of memory");
    return 0;
}

static int parse_seg(reader *r, const am_xml_tok *t, int line)
{
    am_xml_tok u;
    rbuf raw = { 0, 0, 0, 0 };
    int target = r->x.depth - 1;
    if (t->kind == AM_XML_EMPTY) return 0;
    for (;;) {
        am_xml_kind k = am_xml_next(&r->x, &u);
        if (k == AM_XML_END || k == AM_XML_ERROR) { free(raw.p); return fail(r, "file is truncated or damaged"); }
        if (k == AM_XML_CLOSE && r->x.depth == target) break;
        if ((k == AM_XML_OPEN || k == AM_XML_EMPTY) && am_xml_local_is(&u, "trkpt")) {
            am_pt p;
            if (parse_point(r, &u, &p) || add_point(r, line, &p)) { free(raw.p); return -1; }
        } else if (k == AM_XML_OPEN || k == AM_XML_EMPTY) {
            const char *end = skip(r, &u);
            if (!end) { free(raw.p); return -1; }
            rb_add(&raw, u.start, (int)(end - u.start));
        }
    }
    r->g->lines[line].raw_seg = rb_store(r, &raw);
    return r->err ? -1 : 0;
}

/* <trk> or <rte>: name, unknown children, then segments (trk) or points (rte). */
static int parse_line(reader *r, const am_xml_tok *t, int kind)
{
    am_xml_tok u;
    rbuf raw = { 0, 0, 0, 0 };
    char v[1024];
    uint32_t name = 0, head;
    int group = r->g->next_group++, first = r->g->n, line = -1, i;
    int target = r->x.depth - 1;
    if (kind == AM_LINE_RTE && (line = am_gpx_line_new(r->g, kind, group)) < 0) return fail(r, "out of memory");
    while (t->kind == AM_XML_OPEN) {
        am_xml_kind k = am_xml_next(&r->x, &u);
        if (k == AM_XML_END || k == AM_XML_ERROR) { free(raw.p); return fail(r, "file is truncated or damaged"); }
        if (k == AM_XML_CLOSE && r->x.depth == target) break;
        if (k != AM_XML_OPEN && k != AM_XML_EMPTY) continue;
        if (am_xml_local_is(&u, "name")) {
            if (read_text(r, &u, v, sizeof v) < 0) { free(raw.p); return -1; }
            name = am_gpx_str(r->g, v, -1);
        } else if (kind == AM_LINE_TRK && am_xml_local_is(&u, "trkseg")) {
            int l = am_gpx_line_new(r->g, kind, group);
            if (l < 0 || parse_seg(r, &u, l)) { free(raw.p); return fail(r, "out of memory"); }
        } else if (kind == AM_LINE_RTE && am_xml_local_is(&u, "rtept")) {
            am_pt p;
            if (parse_point(r, &u, &p) || add_point(r, line, &p)) { free(raw.p); return -1; }
        } else {
            const char *end = skip(r, &u);
            if (!end) { free(raw.p); return -1; }
            rb_add(&raw, u.start, (int)(end - u.start));
        }
    }
    if (r->g->n == first && am_gpx_line_new(r->g, kind, group) < 0) { free(raw.p); return fail(r, "out of memory"); }
    head = rb_store(r, &raw);
    for (i = first; i < r->g->n; i++) { r->g->lines[i].name = name; r->g->lines[i].raw_head = head; }
    return r->err ? -1 : 0;
}

static int contains(const char *s, int n, const char *needle)
{
    int k = (int)strlen(needle), i;
    for (i = 0; i + k <= n; i++) if (memcmp(s + i, needle, k) == 0) return 1;
    return 0;
}

/* Keeps xmlns:* and a GPX 1.1 xsi:schemaLocation from the root element. */
static void root_attrs(reader *r, const am_xml_tok *t)
{
    const char *p = t->attrs, *end = t->attrs + t->attrs_len;
    rbuf b = { 0, 0, 0, 0 };
    while (p < end) {
        const char *a, *q;
        char quote;
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
        a = p;
        while (p < end && *p != '=') p++;
        q = p;
        while (q < end && *q != '"' && *q != '\'') q++;
        if (q >= end) break;
        quote = *q;
        q = memchr(q + 1, quote, end - q - 1);
        if (!q) break;
        q++;
        if ((p - a > 6 && memcmp(a, "xmlns:", 6) == 0) ||
            (p - a == 18 && memcmp(a, "xsi:schemaLocation", 18) == 0 && contains(a, (int)(q - a), "/GPX/1/1"))) {
            rb_add(&b, " ", 1);
            rb_add(&b, a, (int)(q - a));
        }
        p = q;
    }
    r->g->raw_root = rb_store(r, &b);
}

int am_gpx_read(am_gpx *g, const char *buf, long len, char *err, int errmax)
{
    reader r;
    am_xml_tok t;
    rbuf tail = { 0, 0, 0, 0 };
    int root = 0, done = 0;
    am_gpx_free(g);
    memset(&r, 0, sizeof r);
    r.g = g;
    am_xml_init(&r.x, buf, len);
    while (!r.err && !done) {
        am_xml_kind k = am_xml_next(&r.x, &t);
        if (k == AM_XML_ERROR) fail(&r, root ? "file is truncated or damaged" : "not a GPX file");
        else if (k == AM_XML_END) fail(&r, root ? "file is truncated" : "not a GPX file");
        else if (!root) {
            if (k == AM_XML_TEXT || k == AM_XML_OTHER) continue;
            if (k != AM_XML_OPEN || !am_xml_local_is(&t, "gpx")) { fail(&r, "not a GPX file"); break; }
            root = 1;
            root_attrs(&r, &t);
        } else if (k == AM_XML_CLOSE) done = 1;
        else if (k == AM_XML_OPEN || k == AM_XML_EMPTY) {
            if (am_xml_local_is(&t, "wpt")) {
                am_pt p;
                int w = am_gpx_wpt_line(g, 1);
                if (w < 0) fail(&r, "out of memory");
                else if (!parse_point(&r, &t, &p)) add_point(&r, w, &p);
            } else if (am_xml_local_is(&t, "trk")) parse_line(&r, &t, AM_LINE_TRK);
            else if (am_xml_local_is(&t, "rte")) parse_line(&r, &t, AM_LINE_RTE);
            else {
                const char *end = skip(&r, &t);
                if (!end) break;
                if (am_xml_local_is(&t, "metadata")) {
                    if (!g->raw_meta && !(g->raw_meta = am_gpx_str(g, t.start, (int)(end - t.start)))) fail(&r, "out of memory");
                } else rb_add(&tail, t.start, (int)(end - t.start));
            }
        }
    }
    if (!r.err) g->raw_tail = rb_store(&r, &tail);
    else free(tail.p);
    if (r.err) {
        if (errmax > 0) { strncpy(err, r.err, errmax - 1); err[errmax - 1] = 0; }
        am_gpx_free(g);
        return -1;
    }
    if (errmax > 0) err[0] = 0;
    return 0;
}

/* ---- time ---- */

static int64_t days_from_civil(int y, int m, int d)
{
    int era, yoe, doy, doe;
    y -= m <= 2;
    era = (y >= 0 ? y : y - 399) / 400;
    yoe = y - era * 400;
    doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (int64_t)era * 146097 + doe - 719468;
}

int64_t am_gpx_parse_time(const char *s)
{
    int y, mo, d, h, mi, se, n = 0, oh = 0, om = 0;
    const char *p;
    if (sscanf(s, "%4d-%2d-%2dT%2d:%2d:%2d%n", &y, &mo, &d, &h, &mi, &se, &n) != 6 || n < 19) return INT64_MIN;
    if (mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || se > 60) return INT64_MIN;
    p = s + n;
    if (*p == '.') { p++; while (*p >= '0' && *p <= '9') p++; }
    if (*p == '+' || *p == '-') {
        int sign = *p == '-' ? -1 : 1;
        if (sscanf(p + 1, "%2d:%2d", &oh, &om) != 2) return INT64_MIN;
        oh *= sign;
        om *= sign;
    } else if (*p != 'Z' && *p != 0) return INT64_MIN;
    return days_from_civil(y, mo, d) * 86400 + h * 3600 + mi * 60 + se - oh * 3600 - om * 60;
}

void am_gpx_format_time(int64_t t, char out[21])
{
    int64_t z = (t >= 0 ? t : t - 86399) / 86400, era;
    int64_t secs = t - z * 86400;
    unsigned doe, yoe, doy, mp, d, m;
    int64_t y;
    z += 719468;
    era = (z >= 0 ? z : z - 146096) / 146097;
    doe = (unsigned)(z - era * 146097);
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = (int64_t)yoe + era * 400;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp < 10 ? mp + 3 : mp - 9;
    y += m <= 2;
    {
        char b[64];
        snprintf(b, sizeof b, "%04d-%02u-%02uT%02d:%02d:%02dZ", (int)y, m, d,
                 (int)(secs / 3600), (int)(secs / 60 % 60), (int)(secs % 60));
        memcpy(out, b, 20);
        out[20] = 0;
    }
}

/* ---- writer ---- */

typedef struct { am_gpx_out out; void *ctx; int failed; } writer;

static void w_raw(writer *w, const char *s, int n)
{
    if (!w->failed && n > 0 && w->out(w->ctx, s, n)) w->failed = 1;
}

static void w_str(writer *w, const char *s) { w_raw(w, s, (int)strlen(s)); }

static void w_esc(writer *w, const char *s)
{
    const char *p = s;
    for (; *p; p++) {
        const char *e = *p == '&' ? "&amp;" : *p == '<' ? "&lt;" : *p == '>' ? "&gt;" : *p == '"' ? "&quot;" : NULL;
        if (e) { w_raw(w, s, (int)(p - s)); w_str(w, e); s = p + 1; }
    }
    w_raw(w, s, (int)(p - s));
}

/* Shortest of %.9f without trailing zeros: exact for coordinates written with up to 9 decimals. */
static void w_num(writer *w, double v)
{
    char b[40];
    int n = snprintf(b, sizeof b, "%.9f", v);
    while (n > 1 && b[n - 1] == '0') n--;
    if (b[n - 1] == '.') n--;
    b[n] = 0;
    if (strcmp(b, "-0") == 0) strcpy(b, "0");
    w_str(w, b);
}

static void w_elem(writer *w, const char *ind, const char *tag, const char *text)
{
    w_str(w, ind); w_str(w, "<"); w_str(w, tag); w_str(w, ">");
    w_esc(w, text);
    w_str(w, "</"); w_str(w, tag); w_str(w, ">\n");
}

static void w_point(writer *w, const am_gpx *g, const am_pt *p, const char *tag, const char *ind)
{
    char sub[16];
    snprintf(sub, sizeof sub, "%s ", ind);
    w_str(w, ind); w_str(w, "<"); w_str(w, tag);
    w_str(w, " lat=\""); w_num(w, p->lat); w_str(w, "\" lon=\""); w_num(w, p->lon); w_str(w, "\"");
    if (!(p->flags & (AM_PT_ELE | AM_PT_TIME)) && !p->name && !p->desc && !p->raw) { w_str(w, "/>\n"); return; }
    w_str(w, ">\n");
    if (p->flags & AM_PT_ELE) { w_str(w, sub); w_str(w, "<ele>"); w_num(w, p->ele); w_str(w, "</ele>\n"); }
    if (p->flags & AM_PT_TIME) { char t[21]; am_gpx_format_time(p->time, t); w_elem(w, sub, "time", t); }
    if (p->name) w_elem(w, sub, "name", am_gpx_s(g, p->name));
    if (p->desc) w_elem(w, sub, "desc", am_gpx_s(g, p->desc));
    if (p->raw) { w_str(w, sub); w_str(w, am_gpx_s(g, p->raw)); w_str(w, "\n"); }
    w_str(w, ind); w_str(w, "</"); w_str(w, tag); w_str(w, ">\n");
}

static void w_head(writer *w, const am_gpx *g, const am_line *l)
{
    if (l->name) w_elem(w, "  ", "name", am_gpx_s(g, l->name));
    if (l->raw_head) { w_str(w, "  "); w_str(w, am_gpx_s(g, l->raw_head)); w_str(w, "\n"); }
}

int am_gpx_write(const am_gpx *g, am_gpx_out out, void *ctx)
{
    writer w = { out, ctx, 0 };
    int i, j, kind;
    w_str(&w, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<gpx version=\"1.1\" creator=\"AmiMaps " AM_VERSION
              "\" xmlns=\"http://www.topografix.com/GPX/1/1\"");
    w_str(&w, am_gpx_s(g, g->raw_root));
    w_str(&w, ">\n");
    if (g->raw_meta) { w_str(&w, " "); w_str(&w, am_gpx_s(g, g->raw_meta)); w_str(&w, "\n"); }
    /* GPX 1.1 order: wpt, rte, trk */
    for (kind = AM_LINE_WPT; kind >= AM_LINE_TRK; kind--) {
        for (i = 0; i < g->n; i++) {
            const am_line *l = &g->lines[i];
            if (l->kind != kind) continue;
            if (kind == AM_LINE_WPT) {
                for (j = 0; j < l->n; j++) w_point(&w, g, &l->pts[j], "wpt", " ");
            } else if (kind == AM_LINE_RTE) {
                w_str(&w, " <rte>\n");
                w_head(&w, g, l);
                for (j = 0; j < l->n; j++) w_point(&w, g, &l->pts[j], "rtept", "  ");
                w_str(&w, " </rte>\n");
            } else {
                int first = i == 0 || g->lines[i - 1].kind != AM_LINE_TRK || g->lines[i - 1].group != l->group;
                int last = i == g->n - 1 || g->lines[i + 1].kind != AM_LINE_TRK || g->lines[i + 1].group != l->group;
                if (first) { w_str(&w, " <trk>\n"); w_head(&w, g, l); }
                w_str(&w, "  <trkseg>\n");
                if (l->raw_seg) { w_str(&w, "   "); w_str(&w, am_gpx_s(g, l->raw_seg)); w_str(&w, "\n"); }
                for (j = 0; j < l->n; j++) w_point(&w, g, &l->pts[j], "trkpt", "   ");
                w_str(&w, "  </trkseg>\n");
                if (last) w_str(&w, " </trk>\n");
            }
        }
    }
    if (g->raw_tail) { w_str(&w, " "); w_str(&w, am_gpx_s(g, g->raw_tail)); w_str(&w, "\n"); }
    w_str(&w, "</gpx>\n");
    return w.failed ? -1 : 0;
}
