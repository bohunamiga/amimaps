/* Document-wide tools on one line (or all tracks and routes when line < 0), each as undoable commands. */
#ifndef AM_TOOLS_H
#define AM_TOOLS_H
#include "core/gpx.h"
#include "core/edit.h"
#include "core/srtm.h"
#include "core/track.h"

int am_tool_fill(am_edit *e, am_gpx *g, am_srtm *s, int line, int overwrite);     /* points that got a height */
int am_tool_simplify(am_edit *e, am_gpx *g, int line, double tol_m, int *before);  /* points left; -1 no memory */
int am_tool_smooth(am_edit *e, am_gpx *g, int line, int window);                   /* lines changed */
void am_tool_stats(const am_gpx *g, int line, am_stats *s);                        /* summed over tracks and routes */
/* Text for a requester. lab: 8 labels (points, length, ascent, descent, lowest, highest, time, speed) or NULL = English. */
int am_tool_format_stats(const am_stats *s, const char *const *lab, char *out, int max);

typedef struct { char cache[256], srtm[256]; int cache_on, cache_mb; } am_prefs;   /* cache_mb: disk limit */
void am_prefs_defaults(am_prefs *p, const char *progdir);
int am_prefs_load(am_prefs *p, const char *path);   /* 0 ok; on error p keeps its values */
int am_prefs_save(const am_prefs *p, const char *path);
#endif
