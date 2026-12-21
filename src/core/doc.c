#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/doc.h"
#include "core/platform.h"

int am_doc_init(am_doc *d)
{
    memset(d, 0, sizeof *d);
    am_gpx_init(&d->g);
    d->e = am_edit_new();
    d->sel_line = d->sel_pt = -1;
    return d->e ? 0 : -1;
}

void am_doc_free(am_doc *d)
{
    am_gpx_free(&d->g);
    am_edit_free(d->e);
    d->e = NULL;
}

static void set_err(char *err, int max, const char *msg)
{
    if (max > 0) { strncpy(err, msg, max - 1); err[max - 1] = 0; }
}

int am_doc_load(am_doc *d, const char *path, char *err, int errmax)
{
    am_file *f = am_fopen(path, 0);
    long len;
    char *buf;
    am_gpx g;
    if (!f) { set_err(err, errmax, "cannot open the file"); return -1; }
    len = am_fsize(f);
    buf = len >= 0 ? malloc(len + 1) : NULL;
    if (!buf) { am_fclose(f); set_err(err, errmax, "not enough memory"); return -1; }
    if (am_fread(f, buf, len) != len) { free(buf); am_fclose(f); set_err(err, errmax, "cannot read the file"); return -1; }
    am_fclose(f);
    am_gpx_init(&g);
    if (am_gpx_read(&g, buf, len, err, errmax)) { free(buf); return -1; }
    free(buf);
    am_gpx_free(&d->g);
    d->g = g;
    am_edit_clear(d->e);
    strncpy(d->path, path, sizeof d->path - 1);
    d->path[sizeof d->path - 1] = 0;
    d->sel_line = d->sel_pt = -1;
    return 0;
}

typedef struct { am_file *f; char buf[16384]; int n; int failed; } outbuf;

static int out_flush(outbuf *o)
{
    if (o->n && am_fwrite(o->f, o->buf, o->n) != o->n) o->failed = 1;
    o->n = 0;
    return o->failed ? -1 : 0;
}

static int out_cb(void *ctx, const char *s, int n)
{
    outbuf *o = ctx;
    while (n > 0) {
        int k = (int)sizeof o->buf - o->n;
        if (k > n) k = n;
        memcpy(o->buf + o->n, s, k);
        o->n += k;
        s += k;
        n -= k;
        if (o->n == (int)sizeof o->buf && out_flush(o)) return -1;
    }
    return 0;
}

int am_doc_save(am_doc *d, const char *path, char *err, int errmax)
{
    char tmp[264];
    outbuf *o = malloc(sizeof *o);
    int rc;
    if (!o) { set_err(err, errmax, "not enough memory"); return -1; }
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    o->f = am_fopen(tmp, 1);
    o->n = o->failed = 0;
    if (!o->f) { free(o); set_err(err, errmax, "cannot create the file"); return -1; }
    rc = am_gpx_write(&d->g, out_cb, o);
    if (!rc) rc = out_flush(o);
    if (am_fclose(o->f)) rc = -1;
    free(o);
    if (rc || am_freplace(tmp, path)) { set_err(err, errmax, "cannot write the file (disk full or protected?)"); return -1; }
    if (path != d->path) {
        strncpy(d->path, path, sizeof d->path - 1);
        d->path[sizeof d->path - 1] = 0;
    }
    am_edit_saved(d->e);
    return 0;
}

const char *am_doc_name(const am_doc *d)
{
    const char *p = d->path, *s;
    if (!*p) return "unnamed";
    for (s = p; *s; s++) if (*s == '/' || *s == ':') p = s + 1;
    return p;
}
