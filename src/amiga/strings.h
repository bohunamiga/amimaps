/* Every text the user sees, with the built-in English. The numbers are the catalog ids:
   append new strings at the end, never reorder (tools/make_catalog.py reads this list). */
#ifndef AM_STRINGS_H
#define AM_STRINGS_H

#define AM_STRINGS \
    X(MSG_PROJECT, "Project") \
    X(MSG_OPEN, "Open...") \
    X(MSG_SAVE, "Save") \
    X(MSG_SAVEAS, "Save as...") \
    X(MSG_QUIT, "Quit") \
    X(MSG_EDIT, "Edit") \
    X(MSG_UNDO, "Undo") \
    X(MSG_REDO, "Redo") \
    X(MSG_DELETE, "Delete point") \
    X(MSG_SPLIT, "Split track here") \
    X(MSG_JOIN, "Join with next track") \
    X(MSG_WPTNAME, "Point name...") \
    X(MSG_VIEW, "View") \
    X(MSG_ZIN, "Zoom in") \
    X(MSG_ZOUT, "Zoom out") \
    X(MSG_FIT, "Show whole track") \
    X(MSG_TOOLS, "Tools") \
    X(MSG_FILL, "Fill elevations from SRTM...") \
    X(MSG_PROFILE, "Elevation profile") \
    X(MSG_STATS, "Statistics") \
    X(MSG_SIMPLIFY, "Simplify...") \
    X(MSG_SMOOTH, "Smooth elevations...") \
    X(MSG_SETTINGS, "Settings...") \
    X(MSG_MODE, "Mode") \
    X(MSG_MODE_PAN, "F1 Pan map") \
    X(MSG_MODE_SELECT, "F2 Select and move") \
    X(MSG_MODE_APPEND, "F3 Add points to track") \
    X(MSG_MODE_NEWTRK, "F4 Draw new track") \
    X(MSG_MODE_NEWRTE, "F5 Draw new route") \
    X(MSG_MODE_WPT, "F6 Add waypoint") \
    X(MSG_ST_PAN, "pan") \
    X(MSG_ST_SELECT, "select") \
    X(MSG_ST_APPEND, "add points") \
    X(MSG_ST_NEWTRK, "new track") \
    X(MSG_ST_NEWRTE, "new route") \
    X(MSG_ST_WPT, "waypoint") \
    X(MSG_OFFLINE, "offline") \
    X(MSG_QUEUE, "queue") \
    X(MSG_UNNAMED, "unnamed") \
    X(MSG_OK, "OK") \
    X(MSG_CANCEL, "Cancel") \
    X(MSG_SAVE_DISCARD_CANCEL, "Save|Discard|Cancel") \
    X(MSG_ASK_SAVE, "Save changes to %s?") \
    X(MSG_OPEN_TITLE, "Open GPX file") \
    X(MSG_SAVE_TITLE, "Save GPX file") \
    X(MSG_CANNOT_OPEN, "Cannot open %s:\n%s") \
    X(MSG_CANNOT_SAVE, "Cannot save %s:\n%s") \
    X(MSG_NO_MEMORY, "Not enough memory.") \
    X(MSG_SEL_POINT, "Select a point first (F2).") \
    X(MSG_SEL_LINE, "Select a track or route first (F2).") \
    X(MSG_SEL_LINE_APPEND, "Select a track or route first (F2), then add points (F3).") \
    X(MSG_SEL_SPLIT, "Select an inner point of a track or route (F2), then split.") \
    X(MSG_SEL_JOIN, "Select a track or route that has another one after it.") \
    X(MSG_NEED_PATH, "Open or draw a track or route first.") \
    X(MSG_POINT_NAME, "Point name") \
    X(MSG_NAME, "Name") \
    X(MSG_DESC, "Description") \
    X(MSG_FILL_TITLE, "Fill elevations") \
    X(MSG_SRTM_DIR, "SRTM drawer") \
    X(MSG_OVERWRITE, "Overwrite GPS elevations") \
    X(MSG_NO_HEIGHTS, "No heights found. Put SRTM files named like N52E021.hgt into\n%s") \
    X(MSG_FILLED, "%d points filled") \
    X(MSG_PROFILE_FAIL, "Cannot open the profile window.") \
    X(MSG_PROFILE_EMPTY, "No heights on this line (Tools > Fill elevations).") \
    X(MSG_ALL_LINES, "All tracks and routes") \
    X(MSG_SEL_LINE_NAME, "Selected line") \
    X(MSG_ST_POINTS, "Points") \
    X(MSG_ST_LENGTH, "Length") \
    X(MSG_ST_ASCENT, "Ascent") \
    X(MSG_ST_DESCENT, "Descent") \
    X(MSG_ST_LOWEST, "Lowest") \
    X(MSG_ST_HIGHEST, "Highest") \
    X(MSG_ST_TIME, "Time") \
    X(MSG_ST_SPEED, "Average speed") \
    X(MSG_NUMBER, "Enter a number greater than 0.") \
    X(MSG_SIMPLIFY_TITLE, "Simplify") \
    X(MSG_TOLERANCE, "Tolerance (m)") \
    X(MSG_SIMPLIFIED, "%d -> %d points") \
    X(MSG_SMOOTH_TITLE, "Smooth elevations") \
    X(MSG_WINDOW_PTS, "Window (points)") \
    X(MSG_NOTHING_SMOOTH, "No elevations to smooth.") \
    X(MSG_SETTINGS_TITLE, "Settings") \
    X(MSG_CACHE_DIR, "Tile cache") \
    X(MSG_CACHE_RESTART, "The new tile cache drawer is used after AmiMaps restarts.") \
    X(MSG_PREFS_FAIL, "Cannot save ENVARC:AmiMaps.prefs.") \
    X(MSG_SEARCH, "Find place...") \
    X(MSG_SEARCH_TITLE, "Find place") \
    X(MSG_SEARCH_LABEL, "Name") \
    X(MSG_SEARCH_WAIT, "Searching...") \
    X(MSG_SEARCH_NONE, "Nothing found.") \
    X(MSG_SEARCH_FAIL, "No answer from the search service (network needed).") \
    X(MSG_MODE_MEASURE, "F7 Measure distance") \
    X(MSG_ST_MEASURE, "measure") \
    X(MSG_DISTANCE, "Distance: %s") \
    X(MSG_MEASURE_HINT, "Click points A, B, ...  Del removes the last one, Esc clears.") \
    X(MSG_CACHE_MENU, "Tile cache...") \
    X(MSG_CACHE_TITLE, "Tile cache: %lu MB used%s") \
    X(MSG_CACHE_COUNTING, " (still counting)") \
    X(MSG_CACHE_LIMIT, "Limit (MB)") \
    X(MSG_CACHE_ON, "Keep tiles on disk") \
    X(MSG_CACHE_CLEAR, "Clear tile cache...") \
    X(MSG_CACHE_CLEAR_ASK, "Delete every saved tile (%lu MB)?\nThe map will need the network again.") \
    X(MSG_DELETE_CANCEL, "Delete|Cancel") \
    X(MSG_CACHE_CLEARED, "Deleted %d tiles.")

enum {
#define X(id, en) id,
    AM_STRINGS
#undef X
    MSG_COUNT
};

void am_locale_open(const char *language);   /* NULL = the user's Locale preferences */
void am_locale_close(void);
const char *T(int id);
int am_codeset(void);   /* AM_CS_LATIN1 or AM_CS_LATIN2 (core/text.h), from the language */
#endif
