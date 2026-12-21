#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "core/track.h"

#define R_EARTH 6371008.8
#define DEG (3.14159265358979323846 / 180.0)

double am_dist_m(double lat1, double lon1, double lat2, double lon2)
{
    double dlat = (lat2 - lat1) * DEG, dlon = (lon2 - lon1) * DEG;
    double a = sin(dlat / 2) * sin(dlat / 2) + cos(lat1 * DEG) * cos(lat2 * DEG) * sin(dlon / 2) * sin(dlon / 2);
    if (a > 1) a = 1;
    return 2 * R_EARTH * asin(sqrt(a));
}

void am_track_stats(const am_line *l, double noise_m, am_stats *s)
{
    int i, first_t = -1, last_t = -1, have_ref = 0;
    double ref = 0;
    memset(s, 0, sizeof *s);
    s->points = l->n;
    for (i = 0; i < l->n; i++) {
        const am_pt *p = &l->pts[i];
        if (i > 0) s->length_m += am_dist_m(l->pts[i - 1].lat, l->pts[i - 1].lon, p->lat, p->lon);
        if (p->flags & AM_PT_ELE) {
            if (!s->has_ele || p->ele < s->ele_min) s->ele_min = p->ele;
            if (!s->has_ele || p->ele > s->ele_max) s->ele_max = p->ele;
            s->has_ele = 1;
            /* hysteresis: changes smaller than the noise threshold are GPS jitter */
            if (!have_ref) ref = p->ele, have_ref = 1;
            else if (p->ele - ref >= noise_m) s->ascent_m += p->ele - ref, ref = p->ele;
            else if (ref - p->ele >= noise_m) s->descent_m += ref - p->ele, ref = p->ele;
        }
        if (p->flags & AM_PT_TIME) {
            if (first_t < 0) first_t = i;
            last_t = i;
        }
    }
    if (first_t >= 0 && last_t > first_t) {
        s->has_time = 1;
        s->duration_s = l->pts[last_t].time - l->pts[first_t].time;
        if (s->duration_s > 0) s->speed_kmh = s->length_m / 1000.0 / (s->duration_s / 3600.0);
    }
}

void am_stats_add(am_stats *sum, const am_stats *s)
{
    if (s->has_ele) {
        if (!sum->has_ele || s->ele_min < sum->ele_min) sum->ele_min = s->ele_min;
        if (!sum->has_ele || s->ele_max > sum->ele_max) sum->ele_max = s->ele_max;
        sum->has_ele = 1;
    }
    sum->length_m += s->length_m;
    sum->ascent_m += s->ascent_m;
    sum->descent_m += s->descent_m;
    sum->points += s->points;
    if (s->has_time) {
        sum->has_time = 1;
        sum->duration_s += s->duration_s;
    }
    if (sum->duration_s > 0) sum->speed_kmh = sum->length_m / 1000.0 / (sum->duration_s / 3600.0);
}

/* Distance in metres from p to segment a-b, on a local flat projection around a. */
static double seg_dist(const am_pt *p, const am_pt *a, const am_pt *b)
{
    double k = cos(a->lat * DEG) * DEG * R_EARTH, m = DEG * R_EARTH;
    double dlb = b->lon - a->lon, dlp = p->lon - a->lon;
    double bx, by, px, py, t, len2;
    if (dlb > 180) dlb -= 360; else if (dlb < -180) dlb += 360;
    if (dlp > 180) dlp -= 360; else if (dlp < -180) dlp += 360;
    bx = dlb * k; by = (b->lat - a->lat) * m;
    px = dlp * k; py = (p->lat - a->lat) * m;
    len2 = bx * bx + by * by;
    t = len2 > 0 ? (px * bx + py * by) / len2 : 0;
    if (t < 0) t = 0; else if (t > 1) t = 1;
    px -= t * bx;
    py -= t * by;
    return sqrt(px * px + py * py);
}

int am_track_simplify(const am_line *l, double tol_m, uint8_t *keep)
{
    int *stack, sp = 0, kept = 0, i;
    if (l->n <= 2) {
        for (i = 0; i < l->n; i++) keep[i] = 1;
        return l->n;
    }
    memset(keep, 0, l->n);
    keep[0] = keep[l->n - 1] = 1;
    stack = malloc(2 * l->n * sizeof *stack);
    if (!stack) {                     /* no memory: keep everything */
        memset(keep, 1, l->n);
        return l->n;
    }
    stack[sp++] = 0;
    stack[sp++] = l->n - 1;
    while (sp) {
        int b = stack[--sp], a = stack[--sp], far = -1;
        double dmax = tol_m;
        for (i = a + 1; i < b; i++) {
            double d = seg_dist(&l->pts[i], &l->pts[a], &l->pts[b]);
            if (d > dmax) dmax = d, far = i;
        }
        if (far >= 0) {
            keep[far] = 1;
            stack[sp++] = a; stack[sp++] = far;
            stack[sp++] = far; stack[sp++] = b;
        }
    }
    free(stack);
    for (i = 0; i < l->n; i++) kept += keep[i];
    return kept;
}

void am_track_smooth(const am_line *l, int window, double *ele_out, uint8_t *has_out)
{
    int i, j, h = window / 2;
    for (i = 0; i < l->n; i++) {
        double sum = 0;
        int n = 0;
        has_out[i] = (l->pts[i].flags & AM_PT_ELE) != 0;
        ele_out[i] = l->pts[i].ele;
        if (!has_out[i]) continue;
        for (j = i - h; j <= i + h; j++)
            if (j >= 0 && j < l->n && (l->pts[j].flags & AM_PT_ELE)) sum += l->pts[j].ele, n++;
        ele_out[i] = sum / n;
    }
}

int am_track_profile(const am_line *l, double *dist_out, double *ele_out, int *idx_out)
{
    int i, n = 0;
    double d = 0;
    for (i = 0; i < l->n; i++) {
        if (i > 0) d += am_dist_m(l->pts[i - 1].lat, l->pts[i - 1].lon, l->pts[i].lat, l->pts[i].lon);
        if (l->pts[i].flags & AM_PT_ELE) {
            dist_out[n] = d;
            ele_out[n] = l->pts[i].ele;
            idx_out[n++] = i;
        }
    }
    return n;
}
