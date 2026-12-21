/* Edit commands on an am_gpx with unlimited undo/redo. Each command stores only what it changed. */
#ifndef AM_EDIT_H
#define AM_EDIT_H
#include "core/gpx.h"

typedef struct am_edit am_edit;

am_edit *am_edit_new(void);
void am_edit_free(am_edit *e);
void am_edit_clear(am_edit *e);   /* forget history (after Open); state counts as saved */

/* All return 0 on success, -1 on invalid arguments or no memory (the document is then unchanged). */
int am_edit_replace(am_edit *e, am_gpx *g, int line, int at, int del, const am_pt *ins, int nins);
int am_edit_set_text(am_edit *e, am_gpx *g, int line, int i, const char *name, const char *desc);
int am_edit_new_line(am_edit *e, am_gpx *g, int kind);       /* returns the new line index */
int am_edit_split(am_edit *e, am_gpx *g, int line, int i);   /* points [i..] move to a new line after it */
int am_edit_join(am_edit *e, am_gpx *g, int a, int b);       /* b appended to a, then b removed */
int am_edit_set_ele(am_edit *e, am_gpx *g, int line, const double *ele, const uint8_t *has);

int am_edit_undo(am_edit *e, am_gpx *g);   /* 1 done, 0 nothing to undo */
int am_edit_redo(am_edit *e, am_gpx *g);
int am_edit_can_undo(const am_edit *e);
int am_edit_can_redo(const am_edit *e);
int am_edit_dirty(const am_edit *e);
void am_edit_saved(am_edit *e);
#endif
