/* The open GPX document: model, undo history, file name and selection. */
#ifndef AM_DOC_H
#define AM_DOC_H
#include "core/gpx.h"
#include "core/edit.h"

typedef struct {
    am_gpx g;
    am_edit *e;
    char path[256];      /* "" = not saved yet */
    int sel_line, sel_pt;
} am_doc;

int am_doc_init(am_doc *d);                  /* 0 ok */
void am_doc_free(am_doc *d);
int am_doc_load(am_doc *d, const char *path, char *err, int errmax);   /* on error d is unchanged */
int am_doc_save(am_doc *d, const char *path, char *err, int errmax);   /* writes path.tmp, then replaces */
const char *am_doc_name(const am_doc *d);    /* file part of path, or "unnamed" */
#endif
