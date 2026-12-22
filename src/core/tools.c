#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/tools.h"
#include "core/cache.h"
#include "core/platform.h"

static int is_path(const am_gpx *g, int i) { return g->lines[i].kind != AM_LINE_WPT; }

/* Lines a tool works on: the given one, or every track and route. */
static int first(int line) { return line >= 0 ? line : 0; }
static int last(const am_gpx *g, int line) { return line >= 0 ? (line < g->n ? line : -1) : g->n - 1; }

static int bufs(int n, double **ele, uint8_t **has)
{
    *ele = malloc((n ? n : 1) * sizeof **ele);
    *has = malloc(n ? n : 1);
    if (*ele && *has) return 0;
    free(*ele);
    free(*has);
    return -1;
}

int am_tool_fill(am_edit *e, am_gpx *g, am_srtm *s, int line, int overwrite)
{
    int i, total = 0;
    for (i = first(line); i <= last(g, line); i++) {
        double *ele;
        uint8_t *has;
        int n;
        if (line < 0 && !is_path(g, i)) continue;
        if (bufs(g->lines[i].n, &ele, &has)) return total;
        n = am_srtm_fill(s, &g->lines[i], overwrite, ele, has);
        if (n > 0 && am_edit_set_ele(e, g, i, ele, has) >= 0) total += n;
        free(ele);
        free(has);
    }
    return total;
}

int am_tool_simplify(am_edit *e, am_gpx *g, int line, double tol_m, int *before)
{
    int i, after = 0;
    *before = 0;
    for (i = first(line); i <= last(g, line); i++) {
        const am_line *l = &g->lines[i];
        uint8_t *keep;
        am_pt *pts;
        int n = l->n, m, k, j;
        if (!is_path(g, i)) continue;
        *before += n;
        keep = malloc(n ? n : 1);
        pts = malloc((n ? n : 1) * sizeof *pts);
        if (!keep || !pts) { free(keep); free(pts); return -1; }
        m = am_track_simplify(l, tol_m, keep);
        for (k = 0, j = 0; k < n; k++) if (keep[k]) pts[j++] = l->pts[k];
        if (m < n && am_edit_replace(e, g, i, 0, n, pts, m)) m = n;
        after += m;
        free(keep);
        free(pts);
    }
    return after;
}

int am_tool_smooth(am_edit *e, am_gpx *g, int line, int window)
{
    int i, changed = 0;
    for (i = first(line); i <= last(g, line); i++) {
        double *ele;
        uint8_t *has;
        if (!is_path(g, i)) continue;
        if (bufs(g->lines[i].n, &ele, &has)) return changed;
        am_track_smooth(&g->lines[i], window, ele, has);
        {
            const am_line *l = &g->lines[i];
            int k, diff = 0;
            for (k = 0; k < l->n && !diff; k++) diff = has[k] && ele[k] != l->pts[k].ele;
            if (diff && am_edit_set_ele(e, g, i, ele, has) == 0) changed++;
        }
        free(ele);
        free(has);
    }
    return changed;
}

void am_tool_stats(const am_gpx *g, int line, am_stats *s)
{
    int i;
    memset(s, 0, sizeof *s);
    for (i = first(line); i <= last(g, line); i++) {
        am_stats one;
        if (!is_path(g, i)) continue;
        am_track_stats(&g->lines[i], AM_NOISE_M, &one);
        am_stats_add(s, &one);
    }
}

int am_tool_format_stats(const am_stats *s, const char *const *lab, char *out, int max)
{
    static const char *const en[8] = { "Points", "Length", "Ascent", "Descent", "Lowest", "Highest", "Time", "Average speed" };
    int n;
    if (!lab) lab = en;
    n = snprintf(out, max, "%s: %d\n%s: %.2f km", lab[0], s->points, lab[1], s->length_m / 1000);
    if (s->has_ele && n < max)
        n += snprintf(out + n, max - n, "\n%s: %.0f m\n%s: %.0f m\n%s: %.0f m\n%s: %.0f m",
                      lab[2], s->ascent_m, lab[3], s->descent_m, lab[4], s->ele_min, lab[5], s->ele_max);
    if (s->has_time && n < max)
        n += snprintf(out + n, max - n, "\n%s: %d:%02d:%02d\n%s: %.1f km/h", lab[6], (int)(s->duration_s / 3600),
                      (int)(s->duration_s / 60 % 60), (int)(s->duration_s % 60), lab[7], s->speed_kmh);
    return n < max ? n : max - 1;
}

static void join(char *out, const char *dir, const char *name)
{
    size_t n = strlen(dir);
    snprintf(out, 256, "%s%s%s", dir, n && dir[n - 1] != ':' && dir[n - 1] != '/' ? "/" : "", name);
}

void am_prefs_defaults(am_prefs *p, const char *progdir)
{
    join(p->cache, progdir, "Cache");
    join(p->srtm, progdir, "SRTM");
    p->cache_on = 1;
    p->cache_mb = AM_CACHE_MB_DEFAULT;
}

/* Lines: cache drawer, SRTM drawer, then (since 0.3) cache on 0/1 and its limit in MB. */
int am_prefs_load(am_prefs *p, const char *path)
{
    am_file *f = am_fopen(path, 0);
    char buf[600], *nl, *second, *rest = NULL;
    long n;
    if (!f) return -1;
    n = am_fread(f, buf, sizeof buf - 1);
    am_fclose(f);
    if (n <= 0) return -1;
    buf[n] = 0;
    nl = strchr(buf, '\n');
    if (!nl) return -1;
    *nl = 0;
    second = nl + 1;
    if ((nl = strchr(second, '\n')) != NULL) { *nl = 0; rest = nl + 1; }
    if (!buf[0] || !second[0] || strlen(buf) > 255 || strlen(second) > 255) return -1;
    strcpy(p->cache, buf);
    strcpy(p->srtm, second);
    if (rest && *rest) {
        long on = 1, mb = AM_CACHE_MB_DEFAULT;
        if (sscanf(rest, "%ld %ld", &on, &mb) >= 1) p->cache_on = on != 0;
        if (mb < AM_CACHE_MB_MIN) mb = AM_CACHE_MB_MIN;
        if (mb > AM_CACHE_MB_MAX) mb = AM_CACHE_MB_MAX;
        p->cache_mb = (int)mb;
    }
    return 0;
}

int am_prefs_save(const am_prefs *p, const char *path)
{
    char buf[600];
    am_file *f = am_fopen(path, 1);
    int n = snprintf(buf, sizeof buf, "%s\n%s\n%d\n%d\n", p->cache, p->srtm, p->cache_on, p->cache_mb);
    if (!f) return -1;
    if (am_fwrite(f, buf, n) != n) { am_fclose(f); return -1; }
    return am_fclose(f);
}
