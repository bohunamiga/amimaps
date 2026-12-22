/* Elevation profile window: distance on x, height on y; a click picks the nearest point. */
#ifndef AM_PROFILE_H
#define AM_PROFILE_H
#include <intuition/intuition.h>
#include "core/gpx.h"

int am_profile_open(struct Screen *scr, const am_line *l, int sel_pt);   /* 0 ok (also when already open) */
void am_profile_close(void);
ULONG am_profile_sigmask(void);                    /* 0 when closed */
void am_profile_update(const am_line *l, int sel_pt);   /* NULL line closes nothing, shows "no line" */
/* Handles the window's messages. Returns the point index clicked, -1 none, -2 window closed. */
int am_profile_handle(void);
#endif
