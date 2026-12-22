#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/search.h"
#include "core/geo.h"

int am_search_path(char *out, int max, const char *q, double lat, double lon, int zoom)
{
    static const char hex[] = "0123456789ABCDEF";
    char tail[96];
    int n = snprintf(out, max, "/api/?q="), t;
    const unsigned char *s = (const unsigned char *)q;
    if (n < 0 || n >= max) return -1;
    for (; *s; s++) {
        if ((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || strchr("-_.~", *s)) {
            if (n + 1 >= max) return -1;
            out[n++] = (char)*s;
        } else {
            if (n + 3 >= max) return -1;
            out[n++] = '%';
            out[n++] = hex[*s >> 4];
            out[n++] = hex[*s & 15];
        }
    }
    t = snprintf(tail, sizeof tail, "&limit=15&lat=%.4f&lon=%.4f&zoom=%d", lat, lon, zoom);
    if (n + t >= max) return -1;
    memcpy(out + n, tail, t + 1);
    return n + t;
}

/* ---- a small JSON reader: just enough to walk a GeoJSON answer ---- */

typedef struct { const char *p, *end; int err; } js;

static void ws(js *j) { while (j->p < j->end && (*j->p == ' ' || *j->p == '\n' || *j->p == '\r' || *j->p == '\t')) j->p++; }

static int peek(js *j) { ws(j); return j->p < j->end ? (unsigned char)*j->p : -1; }

static int eat(js *j, int c)
{
    if (peek(j) == c) { j->p++; return 1; }
    return 0;
}

/* Appends one code point as UTF-8 if it fits (whole characters only). */
static void put_cp(char *out, int max, int *n, unsigned cp)
{
    char b[4];
    int k = 0, i;
    if (cp < 0x80) b[k++] = (char)cp;
    else if (cp < 0x800) { b[k++] = (char)(0xC0 | cp >> 6); b[k++] = (char)(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { b[k++] = (char)(0xE0 | cp >> 12); b[k++] = (char)(0x80 | (cp >> 6 & 0x3F)); b[k++] = (char)(0x80 | (cp & 0x3F)); }
    else { b[k++] = (char)(0xF0 | cp >> 18); b[k++] = (char)(0x80 | (cp >> 12 & 0x3F)); b[k++] = (char)(0x80 | (cp >> 6 & 0x3F)); b[k++] = (char)(0x80 | (cp & 0x3F)); }
    if (cp == 0 || *n + k > max - 1) return;
    for (i = 0; i < k; i++) out[(*n)++] = b[i];
}

static int hex4(js *j, unsigned *v)
{
    int i;
    *v = 0;
    if (j->end - j->p < 4) return 0;
    for (i = 0; i < 4; i++) {
        char c = *j->p++;
        *v = *v * 16 + (c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 99);
        if (*v > 0xFFFF) return 0;
    }
    return 1;
}

/* Reads a string into out (UTF-8, cut between whole characters); out may be NULL to skip. */
static int str(js *j, char *out, int max)
{
    int n = 0, full = 0;
    if (!eat(j, '"')) return j->err = 1, 0;
    while (j->p < j->end && *j->p != '"') {
        unsigned char c = (unsigned char)*j->p++;
        if (c == '\\') {
            unsigned cp;
            if (j->p >= j->end) break;
            c = (unsigned char)*j->p++;
            switch (c) {
            case 'n': cp = '\n'; break;
            case 't': cp = '\t'; break;
            case 'r': cp = '\r'; break;
            case 'b': cp = 8; break;
            case 'f': cp = 12; break;
            case 'u':
                if (!hex4(j, &cp)) return j->err = 1, 0;
                if (cp >= 0xD800 && cp < 0xDC00 && j->end - j->p >= 6 && j->p[0] == '\\' && j->p[1] == 'u') {
                    unsigned lo;
                    j->p += 2;
                    if (!hex4(j, &lo)) return j->err = 1, 0;
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                }
                break;
            default: cp = c;
            }
            if (out && !full) put_cp(out, max, &n, cp);
        } else if (out && !full) {
            /* raw UTF-8: copy a whole sequence or stop copying */
            int len = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2, k;
            if (n + len > max - 1) full = 1;
            else {
                out[n++] = (char)c;
                for (k = 1; k < len && j->p < j->end; k++) out[n++] = *j->p++;
            }
        }
    }
    if (j->p >= j->end) return j->err = 1, 0;
    j->p++;
    if (out) out[n] = 0;
    return 1;
}

static double num(js *j)
{
    char b[40];
    int n = 0;
    ws(j);
    while (j->p < j->end && n < 39 && strchr("+-0123456789.eE", *j->p)) b[n++] = *j->p++;
    b[n] = 0;
    if (!n) j->err = 1;
    return strtod(b, NULL);
}

static void skip(js *j, int depth)
{
    int c = peek(j);
    if (j->err) return;
    if (depth > 32) { j->err = 1; return; }
    if (c == '"') str(j, NULL, 0);
    else if (c == '{' || c == '[') {
        int close = c == '{' ? '}' : ']';
        j->p++;
        if (eat(j, close)) return;
        do {
            if (c == '{') { str(j, NULL, 0); if (!eat(j, ':')) { j->err = 1; return; } }
            skip(j, depth + 1);
        } while (!j->err && eat(j, ','));
        if (!eat(j, close)) j->err = 1;
    } else if (c == '-' || (c >= '0' && c <= '9')) num(j);
    else {
        static const char *const lit[] = { "true", "false", "null" };
        int i;
        for (i = 0; i < 3; i++) {
            size_t l = strlen(lit[i]);
            if ((size_t)(j->end - j->p) >= l && !memcmp(j->p, lit[i], l)) { j->p += l; return; }
        }
        j->err = 1;
    }
}

/* Iterates over an object's keys: returns 1 with key filled, 0 at the end. */
static int next_key(js *j, int *first, char *key, int max)
{
    if (j->err) return 0;
    if (*first) {
        *first = 0;
        if (!eat(j, '{')) return j->err = 1, 0;
        if (eat(j, '}')) return 0;
    } else {
        if (eat(j, '}')) return 0;
        if (!eat(j, ',')) return j->err = 1, 0;
    }
    if (!str(j, key, max) || !eat(j, ':')) return j->err = 1, 0;
    return 1;
}

/* Reads up to n numbers of an array; returns how many. */
static int nums(js *j, double *v, int n)
{
    int k = 0;
    if (!eat(j, '[')) return j->err = 1, 0;
    if (eat(j, ']')) return 0;
    do {
        double x = num(j);
        if (k < n) v[k] = x;
        k++;
    } while (!j->err && eat(j, ','));
    if (!eat(j, ']')) j->err = 1;
    return k;
}

enum { F_NAME, F_DISTRICT, F_CITY, F_COUNTY, F_STATE, F_COUNTRY, NF };
static const char *const fields[NF] = { "name", "district", "city", "county", "state", "country" };

/* One feature; returns 1 with p filled, 0 when it has no position, -1 on bad JSON. */
static int feature(js *j, am_place *p)
{
    char key[32], f[NF][80];
    double ext[4], c[2];
    int first = 1, have_pos = 0, have_ext = 0, i;
    memset(f, 0, sizeof f);
    while (next_key(j, &first, key, sizeof key)) {
        if (!strcmp(key, "properties")) {
            int f2 = 1;
            while (next_key(j, &f2, key, sizeof key)) {
                for (i = 0; i < NF && strcmp(key, fields[i]); i++) ;
                if (i < NF && peek(j) == '"') str(j, f[i], sizeof f[i]);
                else if (!strcmp(key, "extent") && peek(j) == '[') have_ext = nums(j, ext, 4) == 4;
                else skip(j, 0);
            }
        } else if (!strcmp(key, "geometry")) {
            int f2 = 1;
            while (next_key(j, &f2, key, sizeof key)) {
                if (!strcmp(key, "coordinates") && peek(j) == '[') have_pos = nums(j, c, 2) >= 2;
                else skip(j, 0);
            }
        } else skip(j, 0);
    }
    if (j->err) return -1;
    if (!have_pos) return 0;
    memset(p, 0, sizeof *p);
    p->lon = c[0];
    p->lat = c[1];
    if (have_ext) {   /* Photon: [west, north, east, south]; taken as min/max to be safe */
        p->has_ext = 1;
        p->west = ext[0] < ext[2] ? ext[0] : ext[2];
        p->east = ext[0] < ext[2] ? ext[2] : ext[0];
        p->south = ext[1] < ext[3] ? ext[1] : ext[3];
        p->north = ext[1] < ext[3] ? ext[3] : ext[1];
    }
    for (i = 0; i < NF && !f[i][0]; i++) ;   /* no name: the first part that exists */
    if (i == NF) return 0;
    strcpy(p->name, f[i]);
    {
        int k, used = 0;
        for (k = F_DISTRICT; k < NF && used < 2; k++) {
            if (!f[k][0] || !strcmp(f[k], p->name) || strstr(p->detail, f[k])) continue;
            if (strlen(p->detail) + strlen(f[k]) + 3 >= sizeof p->detail) break;
            if (used) strcat(p->detail, ", ");
            strcat(p->detail, f[k]);
            used++;
        }
    }
    return 1;
}

int am_search_parse(const char *json, long len, am_place *out, int max)
{
    js j;
    char key[32];
    int first = 1, n = 0, found = 0;
    j.p = json;
    j.end = json + len;
    j.err = 0;
    while (next_key(&j, &first, key, sizeof key)) {
        if (strcmp(key, "features")) { skip(&j, 0); continue; }
        found = 1;
        if (!eat(&j, '[')) return -1;
        if (eat(&j, ']')) continue;
        do {
            am_place p;
            int r = feature(&j, &p), k;
            if (r < 0) return -1;
            if (!r) continue;
            for (k = 0; k < n && (strcmp(out[k].name, p.name) || strcmp(out[k].detail, p.detail)); k++) ;
            if (k < n) {   /* another piece of the same place: grow its extent */
                if (p.has_ext && out[k].has_ext) {
                    if (p.south < out[k].south) out[k].south = p.south;
                    if (p.north > out[k].north) out[k].north = p.north;
                    if (p.west < out[k].west) out[k].west = p.west;
                    if (p.east > out[k].east) out[k].east = p.east;
                }
            } else if (n < max) out[n++] = p;
        } while (!j.err && eat(&j, ','));
        if (!eat(&j, ']')) return -1;
    }
    return j.err || !found ? -1 : n;
}

int am_search_zoom(const am_place *p, int w, int h)
{
    am_wpt a, b;
    int z;
    if (!p->has_ext) return 16;
    am_geo_to_world(p->north, p->west, &a);
    am_geo_to_world(p->south, p->east, &b);
    for (z = 17; z > 1; z--) {
        int s = AM_ZMAX - z;
        if (((b.x - a.x) >> s) <= w * 9 / 10 && ((b.y - a.y) >> s) <= h * 9 / 10) break;
    }
    return z;
}

void am_format_distance(double m, char *out, int max)
{
    if (m < 1000) snprintf(out, max, "%.0f m", m);
    else if (m < 100000) snprintf(out, max, "%.1f km", m / 1000);
    else snprintf(out, max, "%.0f km", m / 1000);
}
