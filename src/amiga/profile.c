#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <exec/memory.h>
#include <intuition/intuition.h>
#include <graphics/gfxmacros.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include "amiga/profile.h"
#include "amiga/compat.h"
#include "core/track.h"
#include "amiga/strings.h"

static struct Window *pw;
static double *dist, *ele;
static int *idx, n, cap, sel = -1, have_line;
static double dmax, emin, emax;
static int px0, py0, pw_, ph_;   /* plot rectangle inside the window */

static void layout(void)
{
    struct RastPort *rp = pw->RPort;
    int tw = TextLength(rp, (STRPTR)"00000 m", 7);
    px0 = pw->BorderLeft + tw + 8;
    py0 = pw->BorderTop + 6;
    pw_ = pw->Width - pw->BorderRight - px0 - 10;
    ph_ = pw->Height - pw->BorderBottom - py0 - rp->TxHeight - 8;
}

static int sx(double d) { return px0 + (dmax > 0 ? (int)(d / dmax * (pw_ - 1)) : 0); }
static int sy(double e) { return py0 + ph_ - 1 - (emax > emin ? (int)((e - emin) / (emax - emin) * (ph_ - 1)) : ph_ / 2); }

static void label(int x, int y, const char *s)
{
    struct RastPort *rp = pw->RPort;
    Move(rp, x, y + rp->TxBaseline);
    Text(rp, (STRPTR)s, strlen(s));
}

static void draw(void)
{
    struct RastPort *rp = pw->RPort;
    struct DrawInfo *di = GetScreenDrawInfo(pw->WScreen);
    UWORD *pens = di ? di->dri_Pens : NULL;
    char b[32];
    int i;
    layout();
    SetAPen(rp, pens ? pens[BACKGROUNDPEN] : 0);
    RectFill(rp, pw->BorderLeft, pw->BorderTop, pw->Width - pw->BorderRight - 1, pw->Height - pw->BorderBottom - 1);
    SetAPen(rp, pens ? pens[TEXTPEN] : 1);
    SetDrMd(rp, JAM1);
    if (pw_ < 20 || ph_ < 20) goto out;
    if (n < 2) { label(px0, py0, T(have_line ? MSG_PROFILE_EMPTY : MSG_SEL_LINE)); goto out; }
    Move(rp, px0 - 1, py0); Draw(rp, px0 - 1, py0 + ph_); Draw(rp, px0 + pw_, py0 + ph_);
    snprintf(b, sizeof b, "%.0f m", emax); label(pw->BorderLeft + 4, py0, b);
    snprintf(b, sizeof b, "%.0f m", emin); label(pw->BorderLeft + 4, py0 + ph_ - rp->TxHeight, b);
    label(px0, py0 + ph_ + 3, "0");
    snprintf(b, sizeof b, "%.2f km", dmax / 1000);
    label(px0 + pw_ - TextLength(rp, (STRPTR)b, strlen(b)), py0 + ph_ + 3, b);
    SetAPen(rp, pens ? pens[FILLPEN] : 3);
    Move(rp, sx(dist[0]), sy(ele[0]));
    for (i = 1; i < n; i++) Draw(rp, sx(dist[i]), sy(ele[i]));
    if (sel >= 0) {   /* marker on the selected point */
        for (i = 0; i < n && idx[i] < sel; i++) ;
        if (i < n) {
            int x = sx(dist[i]);
            SetAPen(rp, pens ? pens[TEXTPEN] : 1);
            Move(rp, x, py0); Draw(rp, x, py0 + ph_ - 1);
            snprintf(b, sizeof b, "%.0f m", ele[i]);
            label(x + 3 < px0 + pw_ - 40 ? x + 3 : x - 43, py0, b);
        }
    }
out:
    if (di) FreeScreenDrawInfo(pw->WScreen, di);
}

void am_profile_update(const am_line *l, int sel_pt)
{
    int i;
    if (!pw) return;
    n = 0;
    sel = sel_pt;
    have_line = l != NULL;
    if (l && l->n > cap) {
        double *d = realloc(dist, l->n * sizeof *d), *e;
        int *x;
        if (d) dist = d;
        e = realloc(ele, l->n * sizeof *e);
        if (e) ele = e;
        x = realloc(idx, l->n * sizeof *x);
        if (x) idx = x;
        if (d && e && x) cap = l->n;
    }
    if (l && l->n <= cap) n = am_track_profile(l, dist, ele, idx);
    dmax = n ? dist[n - 1] : 0;
    emin = emax = n ? ele[0] : 0;
    for (i = 1; i < n; i++) {
        if (ele[i] < emin) emin = ele[i];
        if (ele[i] > emax) emax = ele[i];
    }
    draw();
}

int am_profile_open(struct Screen *scr, const am_line *l, int sel_pt)
{
    if (!pw) {
        pw = OpenWindowTags(NULL, WA_PubScreen, AM_TAG(scr), WA_Title, AM_TAG(T(MSG_PROFILE)),
                            WA_Left, 0, WA_Top, scr->Height - 180, WA_Width, scr->Width > 640 ? 640 : scr->Width,
                            WA_Height, 170, WA_MinWidth, 200, WA_MinHeight, 90, WA_MaxWidth, -1, WA_MaxHeight, -1,
                            WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_CloseGadget, TRUE, WA_SizeGadget, TRUE,
                            WA_SimpleRefresh, TRUE, WA_Activate, FALSE,
                            WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_NEWSIZE | IDCMP_REFRESHWINDOW | IDCMP_MOUSEBUTTONS,
                            TAG_DONE);
        if (!pw) return -1;
    }
    am_profile_update(l, sel_pt);
    return 0;
}

void am_profile_close(void)
{
    if (pw) CloseWindow(pw);
    pw = NULL;
    free(dist); free(ele); free(idx);
    dist = ele = NULL;
    idx = NULL;
    n = cap = 0;
}

ULONG am_profile_sigmask(void) { return pw ? 1UL << pw->UserPort->mp_SigBit : 0; }

int am_profile_handle(void)
{
    struct IntuiMessage *im;
    int result = -1, closed = 0;
    if (!pw) return -1;
    while ((im = (struct IntuiMessage *)GetMsg(pw->UserPort)) != NULL) {
        ULONG cls = im->Class;
        UWORD code = im->Code;
        int mx = im->MouseX;
        if (cls == IDCMP_REFRESHWINDOW) { BeginRefresh(pw); draw(); EndRefresh(pw, TRUE); }
        ReplyMsg((struct Message *)im);
        if (cls == IDCMP_CLOSEWINDOW) closed = 1;
        else if (cls == IDCMP_NEWSIZE) draw();
        else if (cls == IDCMP_MOUSEBUTTONS && code == SELECTDOWN && n >= 2 && pw_ > 0) {
            double d = (double)(mx - px0) / (pw_ - 1) * dmax;
            int i, best = 0;
            for (i = 1; i < n; i++) if (fabs(dist[i] - d) < fabs(dist[best] - d)) best = i;
            result = idx[best];
        }
    }
    if (closed) { am_profile_close(); return -2; }
    return result;
}
