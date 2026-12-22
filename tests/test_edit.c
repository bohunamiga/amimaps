#include <stdlib.h>
#include "t.h"
#include "core/edit.h"

static void make(am_gpx *g, int n)
{
    int l, i;
    am_gpx_init(g);
    l = am_gpx_line_new(g, AM_LINE_TRK, g->next_group++);
    g->lines[l].name = am_gpx_str(g, "Trk", -1);
    g->lines[l].raw_head = am_gpx_str(g, "<type>run</type>", -1);
    for (i = 0; i < n; i++) {
        am_pt p;
        memset(&p, 0, sizeof p);
        am_gpx_pt_set(&p, 50 + i * 0.01, 20 + i * 0.01);
        p.raw = am_gpx_str(g, "<hdop>1</hdop>", -1);
        am_gpx_pts_replace(g, l, i, 0, &p, 1);
    }
}

void test_edit_move_undo(void)
{
    am_gpx g;
    am_edit *e = am_edit_new();
    am_pt p;
    make(&g, 3);
    p = g.lines[0].pts[1];
    am_gpx_pt_set(&p, 51, 21);
    T_EQ_INT(am_edit_replace(e, &g, 0, 1, 1, &p, 1), 0);
    T_ASSERT(g.lines[0].pts[1].lat == 51);
    T_ASSERT(strcmp(am_gpx_s(&g, g.lines[0].pts[1].raw), "<hdop>1</hdop>") == 0);
    T_EQ_INT(am_edit_undo(e, &g), 1);
    T_ASSERT(g.lines[0].pts[1].lat == 50.01);
    T_ASSERT(g.lines[0].pts[1].w.x != p.w.x);
    T_EQ_INT(am_edit_undo(e, &g), 0);
    T_EQ_INT(am_edit_redo(e, &g), 1);
    T_ASSERT(g.lines[0].pts[1].lat == 51);
    T_EQ_INT(am_edit_redo(e, &g), 0);
    am_edit_free(e);
    am_gpx_free(&g);
}

void test_edit_delete_last(void)
{
    am_gpx g;
    am_edit *e = am_edit_new();
    make(&g, 1);
    T_EQ_INT(am_edit_replace(e, &g, 0, 0, 1, NULL, 0), 0);
    T_EQ_INT(g.n, 1);
    T_EQ_INT(g.lines[0].n, 0);
    T_EQ_INT(am_edit_replace(e, &g, 0, 0, 1, NULL, 0), -1);   /* nothing left to delete */
    T_EQ_INT(am_edit_undo(e, &g), 1);
    T_EQ_INT(g.lines[0].n, 1);
    am_edit_free(e);
    am_gpx_free(&g);
}

void test_edit_split_ends(void)
{
    am_gpx g;
    am_edit *e = am_edit_new();
    make(&g, 4);
    T_EQ_INT(am_edit_split(e, &g, 0, 0), -1);
    T_EQ_INT(am_edit_split(e, &g, 0, 4), -1);
    T_EQ_INT(am_edit_split(e, &g, 0, 1), 0);
    T_EQ_INT(g.n, 2);
    T_EQ_INT(g.lines[0].n, 1);
    T_EQ_INT(g.lines[1].n, 3);
    T_ASSERT(g.lines[0].group != g.lines[1].group);
    T_ASSERT(strcmp(am_gpx_s(&g, g.lines[1].raw_head), "<type>run</type>") == 0);
    T_ASSERT(strcmp(am_gpx_s(&g, g.lines[1].name), "Trk") == 0);
    T_EQ_INT(am_edit_undo(e, &g), 1);
    T_EQ_INT(g.n, 1);
    T_EQ_INT(g.lines[0].n, 4);
    T_ASSERT(g.lines[0].pts[3].lat == 50.03);
    am_edit_free(e);
    am_gpx_free(&g);
}

void test_edit_join_self(void)
{
    am_gpx g;
    am_edit *e = am_edit_new();
    make(&g, 2);
    T_EQ_INT(am_edit_join(e, &g, 0, 0), -1);
    T_EQ_INT(am_edit_join(e, &g, 0, 5), -1);
    T_EQ_INT(am_edit_can_undo(e), 0);
    am_edit_free(e);
    am_gpx_free(&g);
}

void test_edit_join_undo(void)
{
    am_gpx g;
    am_edit *e = am_edit_new();
    int b;
    make(&g, 2);
    b = am_edit_new_line(e, &g, AM_LINE_TRK);
    T_EQ_INT(b, 1);
    {
        am_pt p;
        memset(&p, 0, sizeof p);
        am_gpx_pt_set(&p, 10, 10);
        T_EQ_INT(am_edit_replace(e, &g, b, 0, 0, &p, 1), 0);
    }
    /* join the first into the second: indexes shift when the earlier line goes */
    T_EQ_INT(am_edit_join(e, &g, 1, 0), 0);
    T_EQ_INT(g.n, 1);
    T_EQ_INT(g.lines[0].n, 3);
    T_ASSERT(g.lines[0].pts[0].lat == 10);
    T_ASSERT(g.lines[0].pts[2].lat == 50.01);
    T_EQ_INT(am_edit_undo(e, &g), 1);
    T_EQ_INT(g.n, 2);
    T_EQ_INT(g.lines[0].n, 2);
    T_EQ_INT(g.lines[1].n, 1);
    T_ASSERT(strcmp(am_gpx_s(&g, g.lines[0].name), "Trk") == 0);
    T_EQ_INT(am_edit_undo(e, &g), 1);
    T_EQ_INT(am_edit_undo(e, &g), 1);
    T_EQ_INT(g.n, 1);
    T_EQ_INT(am_edit_redo(e, &g), 1);
    T_EQ_INT(am_edit_redo(e, &g), 1);
    T_EQ_INT(am_edit_redo(e, &g), 1);
    T_EQ_INT(g.n, 1);
    T_EQ_INT(g.lines[0].n, 3);
    am_edit_free(e);
    am_gpx_free(&g);
}

void test_undo_redo_cleared(void)
{
    am_gpx g;
    am_edit *e = am_edit_new();
    make(&g, 3);
    T_EQ_INT(am_edit_replace(e, &g, 0, 0, 1, NULL, 0), 0);
    T_EQ_INT(am_edit_undo(e, &g), 1);
    T_EQ_INT(am_edit_can_redo(e), 1);
    T_EQ_INT(am_edit_replace(e, &g, 0, 2, 1, NULL, 0), 0);
    T_EQ_INT(am_edit_redo(e, &g), 0);
    T_EQ_INT(g.lines[0].n, 2);
    T_ASSERT(g.lines[0].pts[0].lat == 50);
    am_edit_free(e);
    am_gpx_free(&g);
}

void test_edit_dirty(void)
{
    am_gpx g;
    am_edit *e = am_edit_new();
    make(&g, 3);
    T_EQ_INT(am_edit_dirty(e), 0);
    am_edit_replace(e, &g, 0, 0, 1, NULL, 0);
    T_EQ_INT(am_edit_dirty(e), 1);
    am_edit_saved(e);
    T_EQ_INT(am_edit_dirty(e), 0);
    am_edit_undo(e, &g);
    T_EQ_INT(am_edit_dirty(e), 1);
    am_edit_redo(e, &g);
    T_EQ_INT(am_edit_dirty(e), 0);
    am_edit_undo(e, &g);
    am_edit_replace(e, &g, 0, 1, 1, NULL, 0);   /* the saved state is now unreachable */
    T_EQ_INT(am_edit_dirty(e), 1);
    am_edit_undo(e, &g);
    T_EQ_INT(am_edit_dirty(e), 1);
    am_edit_free(e);
    am_gpx_free(&g);
}

void test_edit_text_ele(void)
{
    am_gpx g;
    am_edit *e = am_edit_new();
    double ele[3] = { 100, 0, 120 };
    uint8_t has[3] = { 1, 0, 1 };
    make(&g, 3);
    T_EQ_INT(am_edit_set_text(e, &g, 0, 1, "Szczyt", "opis"), 0);
    T_ASSERT(strcmp(am_gpx_s(&g, g.lines[0].pts[1].name), "Szczyt") == 0);
    T_EQ_INT(am_edit_set_ele(e, &g, 0, ele, has), 0);
    T_ASSERT(g.lines[0].pts[2].ele == 120 && (g.lines[0].pts[2].flags & AM_PT_ELE));
    T_ASSERT(!(g.lines[0].pts[1].flags & AM_PT_ELE));
    T_EQ_INT(am_edit_undo(e, &g), 1);
    T_ASSERT(!(g.lines[0].pts[2].flags & AM_PT_ELE));
    T_EQ_INT(am_edit_undo(e, &g), 1);
    T_EQ_INT(g.lines[0].pts[1].name, 0);
    am_edit_free(e);
    am_gpx_free(&g);
}

/* F4 new track, F6 creates the waypoint line after it, undo everything, redo:
   the track must come back at its own index and redo must advance. */
void test_edit_redo_newline_with_wpt(void)
{
    am_gpx g;
    am_edit *e = am_edit_new();
    am_pt p;
    int t, w;
    am_gpx_init(&g);
    memset(&p, 0, sizeof p);
    am_gpx_pt_set(&p, 52, 21);
    t = am_edit_new_line(e, &g, AM_LINE_TRK);
    T_EQ_INT(am_edit_replace(e, &g, t, 0, 0, &p, 1), 0);
    w = am_edit_new_line(e, &g, AM_LINE_WPT);
    T_ASSERT(w > t);
    T_EQ_INT(am_edit_replace(e, &g, w, 0, 0, &p, 1), 0);
    while (am_edit_undo(e, &g)) ;
    T_EQ_INT(g.n, 0);
    while (am_edit_redo(e, &g)) ;
    T_EQ_INT(g.n, 2);
    T_EQ_INT(g.lines[t].kind, AM_LINE_TRK);
    T_EQ_INT(g.lines[w].kind, AM_LINE_WPT);
    T_EQ_INT(g.lines[w].n, 1);
    T_EQ_INT(am_edit_can_redo(e), 0);
    am_edit_free(e);
    am_gpx_free(&g);
}

/* A waypoint line made outside the history must not break redo of a track made before it. */
void test_edit_redo_newline_index_shift(void)
{
    am_gpx g;
    am_edit *e = am_edit_new();
    int t;
    am_gpx_init(&g);
    am_gpx_line_new(&g, AM_LINE_TRK, 0);
    t = am_edit_new_line(e, &g, AM_LINE_TRK);
    am_gpx_wpt_line(&g, 1);              /* appended after the new track */
    T_EQ_INT(am_edit_undo(e, &g), 1);    /* waypoint line slides to index 1 */
    T_EQ_INT(am_edit_redo(e, &g), 1);
    T_EQ_INT(g.n, 3);
    T_EQ_INT(g.lines[t].kind, AM_LINE_TRK);
    T_EQ_INT(am_edit_redo(e, &g), 0);
    T_EQ_INT(g.n, 3);
    am_edit_free(e);
    am_gpx_free(&g);
}
