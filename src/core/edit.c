#include <stdlib.h>
#include <string.h>
#include "core/edit.h"

enum { OP_REPLACE, OP_TEXT, OP_NEWLINE, OP_SPLIT, OP_JOIN, OP_ELE };

typedef struct {
    int op, line, at, b, n;
    am_pt *del, *ins;            /* REPLACE: removed and inserted points */
    int ndel, nins;
    uint32_t old_name, old_desc, new_name, new_desc;   /* TEXT */
    int kind, group;             /* NEWLINE, SPLIT: the new line */
    am_line saved;               /* JOIN: the removed line without points */
    int *idx;                    /* ELE: changed points */
    double *old_ele, *new_ele;
    uint8_t *old_has, *new_has;
} cmd;

struct am_edit { cmd **c; int n, cap, pos, saved; };

am_edit *am_edit_new(void) { return calloc(1, sizeof(am_edit)); }

static void cmd_free(cmd *c)
{
    if (!c) return;
    free(c->del); free(c->ins); free(c->idx);
    free(c->old_ele); free(c->new_ele); free(c->old_has); free(c->new_has);
    free(c);
}

void am_edit_clear(am_edit *e)
{
    int i;
    for (i = 0; i < e->n; i++) cmd_free(e->c[i]);
    e->n = e->pos = e->saved = 0;
}

void am_edit_free(am_edit *e)
{
    if (!e) return;
    am_edit_clear(e);
    free(e->c);
    free(e);
}

static am_pt *copy_pts(const am_pt *p, int n)
{
    am_pt *c;
    if (n <= 0) return NULL;
    c = malloc(n * sizeof *c);
    if (c) memcpy(c, p, n * sizeof *c);
    return c;
}

static void set_ele(am_gpx *g, const cmd *c, const double *ele, const uint8_t *has)
{
    int k;
    for (k = 0; k < c->n; k++) {
        am_pt *p = &g->lines[c->line].pts[c->idx[k]];
        p->ele = ele[k];
        p->flags = has[k] ? p->flags | AM_PT_ELE : p->flags & ~AM_PT_ELE;
    }
}

static int apply(am_gpx *g, cmd *c, int undo)
{
    am_line *l;
    switch (c->op) {
    case OP_REPLACE:
        return undo ? am_gpx_pts_replace(g, c->line, c->at, c->nins, c->del, c->ndel)
                    : am_gpx_pts_replace(g, c->line, c->at, c->ndel, c->ins, c->nins);
    case OP_TEXT: {
        am_pt *p = &g->lines[c->line].pts[c->at];
        p->name = undo ? c->old_name : c->new_name;
        p->desc = undo ? c->old_desc : c->new_desc;
        return 0;
    }
    case OP_NEWLINE:
        if (undo) { am_gpx_line_remove(g, c->line); return 0; }
        {   /* inserted at its own index: lines made outside the history may follow it */
            am_line nl;
            memset(&nl, 0, sizeof nl);
            nl.kind = c->kind;
            nl.group = c->group;
            return c->line <= g->n ? am_gpx_line_insert(g, c->line, &nl) : -1;
        }
    case OP_SPLIT:
        if (!undo) {
            am_line nl = g->lines[c->line];
            int n = nl.n - c->at;
            nl.group = c->group;
            nl.pts = NULL;
            nl.n = nl.cap = 0;
            if (am_gpx_line_insert(g, c->line + 1, &nl)) return -1;
            l = &g->lines[c->line];
            if (am_gpx_pts_replace(g, c->line + 1, 0, 0, &l->pts[c->at], n)) { am_gpx_line_remove(g, c->line + 1); return -1; }
            return am_gpx_pts_replace(g, c->line, c->at, n, NULL, 0);
        } else {
            am_line *nl = &g->lines[c->line + 1];
            if (am_gpx_pts_replace(g, c->line, g->lines[c->line].n, 0, nl->pts, nl->n)) return -1;
            am_gpx_line_remove(g, c->line + 1);
            return 0;
        }
    case OP_JOIN:
        if (!undo) {
            am_line *b = &g->lines[c->b];
            c->saved = *b;
            c->saved.pts = NULL;
            c->saved.n = c->saved.cap = 0;
            c->ndel = b->n;
            c->at = g->lines[c->line].n;
            if (am_gpx_pts_replace(g, c->line, c->at, 0, b->pts, b->n)) return -1;
            am_gpx_line_remove(g, c->b);
            return 0;
        } else {
            int a = c->line - (c->b < c->line);
            am_line nl = c->saved;
            nl.pts = copy_pts(&g->lines[a].pts[c->at], c->ndel);
            nl.n = nl.cap = c->ndel;
            if (c->ndel && !nl.pts) return -1;
            if (am_gpx_line_insert(g, c->b, &nl)) { free(nl.pts); return -1; }
            return am_gpx_pts_replace(g, c->line, c->at, c->ndel, NULL, 0);
        }
    case OP_ELE:
        set_ele(g, c, undo ? c->old_ele : c->new_ele, undo ? c->old_has : c->new_has);
        return 0;
    }
    return -1;
}

/* Applies a new command and puts it on the undo stack; frees it on failure. */
static int push(am_edit *e, am_gpx *g, cmd *c)
{
    int i;
    if (!c) return -1;
    if (e->n == e->cap) {
        int cap = e->cap ? e->cap * 2 : 64;
        cmd **p = realloc(e->c, cap * sizeof *p);
        if (!p) { cmd_free(c); return -1; }
        e->c = p;
        e->cap = cap;
    }
    if (apply(g, c, 0)) { cmd_free(c); return -1; }
    for (i = e->pos; i < e->n; i++) cmd_free(e->c[i]);
    if (e->saved > e->pos) e->saved = -1;   /* the saved state can no longer be reached */
    e->n = e->pos;
    e->c[e->n++] = c;
    e->pos = e->n;
    return 0;
}

static int line_ok(const am_gpx *g, int line) { return line >= 0 && line < g->n; }

int am_edit_replace(am_edit *e, am_gpx *g, int line, int at, int del, const am_pt *ins, int nins)
{
    cmd *c;
    if (!line_ok(g, line) || at < 0 || del < 0 || nins < 0 || at + del > g->lines[line].n || (del == 0 && nins == 0)) return -1;
    c = calloc(1, sizeof *c);
    if (!c) return -1;
    c->op = OP_REPLACE;
    c->line = line;
    c->at = at;
    c->ndel = del;
    c->nins = nins;
    c->del = copy_pts(&g->lines[line].pts[at], del);
    c->ins = copy_pts(ins, nins);
    if ((del && !c->del) || (nins && !c->ins)) { cmd_free(c); return -1; }
    return push(e, g, c);
}

int am_edit_set_text(am_edit *e, am_gpx *g, int line, int i, const char *name, const char *desc)
{
    cmd *c;
    if (!line_ok(g, line) || i < 0 || i >= g->lines[line].n) return -1;
    c = calloc(1, sizeof *c);
    if (!c) return -1;
    c->op = OP_TEXT;
    c->line = line;
    c->at = i;
    c->old_name = g->lines[line].pts[i].name;
    c->old_desc = g->lines[line].pts[i].desc;
    c->new_name = name && *name ? am_gpx_str(g, name, -1) : 0;
    c->new_desc = desc && *desc ? am_gpx_str(g, desc, -1) : 0;
    return push(e, g, c);
}

int am_edit_new_line(am_edit *e, am_gpx *g, int kind)
{
    cmd *c = calloc(1, sizeof *c);
    if (!c) return -1;
    c->op = OP_NEWLINE;
    c->kind = kind;
    c->group = g->next_group++;
    c->line = g->n;
    return push(e, g, c) ? -1 : c->line;
}

int am_edit_split(am_edit *e, am_gpx *g, int line, int i)
{
    cmd *c;
    if (!line_ok(g, line) || g->lines[line].kind == AM_LINE_WPT || i <= 0 || i >= g->lines[line].n) return -1;
    c = calloc(1, sizeof *c);
    if (!c) return -1;
    c->op = OP_SPLIT;
    c->line = line;
    c->at = i;
    c->group = g->next_group++;
    return push(e, g, c);
}

int am_edit_join(am_edit *e, am_gpx *g, int a, int b)
{
    cmd *c;
    if (!line_ok(g, a) || !line_ok(g, b) || a == b || g->lines[a].kind == AM_LINE_WPT || g->lines[a].kind != g->lines[b].kind) return -1;
    c = calloc(1, sizeof *c);
    if (!c) return -1;
    c->op = OP_JOIN;
    c->line = a;
    c->b = b;
    return push(e, g, c);
}

int am_edit_set_ele(am_edit *e, am_gpx *g, int line, const double *ele, const uint8_t *has)
{
    cmd *c;
    const am_line *l;
    int i, n = 0;
    if (!line_ok(g, line)) return -1;
    l = &g->lines[line];
    for (i = 0; i < l->n; i++) {
        int old = (l->pts[i].flags & AM_PT_ELE) != 0;
        if (old != (has[i] != 0) || (has[i] && l->pts[i].ele != ele[i])) n++;
    }
    if (n == 0) return 0;
    c = calloc(1, sizeof *c);
    if (!c) return -1;
    c->op = OP_ELE;
    c->line = line;
    c->n = n;
    c->idx = malloc(n * sizeof *c->idx);
    c->old_ele = malloc(n * sizeof(double));
    c->new_ele = malloc(n * sizeof(double));
    c->old_has = malloc(n);
    c->new_has = malloc(n);
    if (!c->idx || !c->old_ele || !c->new_ele || !c->old_has || !c->new_has) { cmd_free(c); return -1; }
    for (i = 0, n = 0; i < l->n; i++) {
        int old = (l->pts[i].flags & AM_PT_ELE) != 0;
        if (old != (has[i] != 0) || (has[i] && l->pts[i].ele != ele[i])) {
            c->idx[n] = i;
            c->old_ele[n] = l->pts[i].ele;
            c->old_has[n] = (uint8_t)old;
            c->new_ele[n] = has[i] ? ele[i] : l->pts[i].ele;
            c->new_has[n] = has[i] != 0;
            n++;
        }
    }
    return push(e, g, c);
}

int am_edit_undo(am_edit *e, am_gpx *g)
{
    if (e->pos == 0 || apply(g, e->c[e->pos - 1], 1)) return 0;
    e->pos--;
    return 1;
}

int am_edit_redo(am_edit *e, am_gpx *g)
{
    if (e->pos == e->n || apply(g, e->c[e->pos], 0)) return 0;
    e->pos++;
    return 1;
}

int am_edit_can_undo(const am_edit *e) { return e->pos > 0; }
int am_edit_can_redo(const am_edit *e) { return e->pos < e->n; }
int am_edit_dirty(const am_edit *e) { return e->pos != e->saved; }
void am_edit_saved(am_edit *e) { e->saved = e->pos; }
