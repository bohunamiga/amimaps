/* Place search with suggestions while typing: Photon (photon.komoot.io, OSM data), which allows
   search-as-you-type; Nominatim forbids it. No I/O here: URL building and answer parsing. */
#ifndef AM_SEARCH_H
#define AM_SEARCH_H

#define AM_SEARCH_HOST "photon.komoot.io"
#define AM_SEARCH_MAX 10

typedef struct {
    char name[80];        /* UTF-8 */
    char detail[120];     /* UTF-8, e.g. "Śródmieście, Warszawa" */
    double lat, lon;
    double south, west, north, east;   /* extent, valid when has_ext */
    int has_ext;
} am_place;

/* path + query for AM_SEARCH_HOST; q in UTF-8. Returns length, -1 when it does not fit. */
int am_search_path(char *out, int max, const char *q, double lat, double lon, int zoom);
/* Parses a GeoJSON answer; merges entries with the same name and detail (street pieces).
   Returns the number of places, -1 when the text is not a Photon answer. */
int am_search_parse(const char *json, long len, am_place *out, int max);
/* Map zoom that shows the place: its extent fits w x h pixels, at most 17; 16 without extent. */
int am_search_zoom(const am_place *p, int w, int h);
/* "850 m", "12.4 km", "1234 km" */
void am_format_distance(double m, char *out, int max);
#endif
