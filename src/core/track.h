/* Track maths: distance, statistics, Douglas-Peucker, elevation smoothing and profile. */
#ifndef AM_TRACK_H
#define AM_TRACK_H
#include "core/gpx.h"

double am_dist_m(double lat1, double lon1, double lat2, double lon2);   /* haversine, R = 6371008.8 m */

typedef struct {
    double length_m, ascent_m, descent_m, ele_min, ele_max;
    int has_ele;
    int64_t duration_s;
    double speed_kmh;
    int has_time;
    int points;
} am_stats;

#define AM_NOISE_M 3.0
void am_track_stats(const am_line *l, double noise_m, am_stats *s);
void am_stats_add(am_stats *sum, const am_stats *s);                    /* sums several lines */
int am_track_simplify(const am_line *l, double tol_m, uint8_t *keep);   /* keep[i] = 1/0, returns kept count */
void am_track_smooth(const am_line *l, int window, double *ele_out, uint8_t *has_out);
int am_track_profile(const am_line *l, double *dist_out, double *ele_out, int *idx_out); /* points with ele */
#endif
