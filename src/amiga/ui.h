/* Small dialogs: ASL file and drawer requesters, a form with up to two text fields and a checkbox,
   and EasyRequest questions. All are modal to the map window. */
#ifndef AM_UI_H
#define AM_UI_H
#include <intuition/intuition.h>

int am_ui_file(struct Window *w, const char *title, int save, int drawers_only, char *path, int max); /* 1 chosen */
/* Fields: label2 NULL = one field; check NULL = no checkbox. Returns 1 on OK. */
int am_ui_form(struct Window *w, const char *title, const char *label1, char *text1,
               const char *label2, char *text2, int max, const char *check, int *checked);
int am_ui_ask(struct Window *w, const char *title, const char *text, const char *buttons); /* EasyRequest result */
void am_ui_busy(struct Window *w, int busy);   /* busy pointer */
#endif
