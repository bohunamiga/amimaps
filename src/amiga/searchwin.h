/* Search window: a text field and, under it, a list of suggestions that follows the typing. */
#ifndef AM_SEARCHWIN_H
#define AM_SEARCHWIN_H
#include <intuition/intuition.h>
#include "core/search.h"

int am_searchwin_open(struct Window *parent);   /* 0 ok (also when already open: brought to front) */
void am_searchwin_close(void);
ULONG am_searchwin_sigmask(void);                  /* 0 when closed */
/* Shows an answer; n < 0 means no network or no answer. Ignored when q is not the last query sent. */
void am_searchwin_results(const char *q_utf8, const am_place *p, int n);

enum { AM_SW_NONE, AM_SW_QUERY, AM_SW_PICK, AM_SW_CLOSED };
/* Handles the window's messages. AM_SW_QUERY: q (UTF-8) should be searched now.
   AM_SW_PICK: *pick is the chosen place, the window has closed itself. */
int am_searchwin_handle(char *q, int qmax, am_place *pick);
#endif
