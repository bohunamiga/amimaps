#include <stdio.h>
#include <string.h>
#include <exec/lists.h>
#include <intuition/intuition.h>
#include <libraries/gadtools.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/gadtools.h>
#include <proto/graphics.h>
#include <intuition/sghooks.h>
#include <devices/inputevent.h>
#include <clib/alib_protos.h>
#include "amiga/searchwin.h"
#include "amiga/compat.h"
#include "amiga/strings.h"
#include "core/text.h"

#define QMAX 41          /* characters typed; keeps the request line short */
#define TICKS_WAIT 4     /* IntuiTicks (1/10 s) without typing before asking */
#define MIN_CHARS 3

enum { G_TEXT = 1, G_LIST };

static struct Window *sw;
static struct Gadget *glist, *text_g, *list_g;
static APTR vi;
static struct List items;
static struct Node nodes[AM_SEARCH_MAX + 1];
static char labels[AM_SEARCH_MAX + 1][128];
static am_place places[AM_SEARCH_MAX];
static int nplaces, idle, dirty;
static char typed[QMAX + 1], sent[3 * QMAX + 1];
static struct Hook edit_hook;

/* Keys with Amiga held are commands, not text: without menus in this window Intuition would
   type them into the field (Amiga+F wrote an "f"). */
static ULONG edit_fn(struct Hook *h, struct SGWork *sgw, ULONG *msg)
{
    (void)h;
    if (*msg != SGH_KEY) return 0;
    if (sgw->IEvent->ie_Code == 0x45) {   /* Esc: leave the field with code 27, the window closes */
        sgw->Actions = (sgw->Actions | SGA_END) & ~SGA_USE;
        sgw->Code = 27;
        return 1;
    }
    if (sgw->EditOp == EO_INSERTCHAR || sgw->EditOp == EO_REPLACECHAR)
        if (sgw->IEvent->ie_Qualifier & (IEQUALIFIER_LCOMMAND | IEQUALIFIER_RCOMMAND)) sgw->Actions &= ~SGA_USE;
    return 1;
}

static void set_list(int n, const char *message)
{
    int i;
    GT_SetGadgetAttrs(list_g, sw, NULL, GTLV_Labels, ~0UL, TAG_DONE);
    items.lh_Head = (struct Node *)&items.lh_Tail; items.lh_Tail = NULL; items.lh_TailPred = (struct Node *)&items.lh_Head;
    if (message) {
        strncpy(labels[0], message, sizeof labels[0] - 1);
        labels[0][sizeof labels[0] - 1] = 0;
        nodes[0].ln_Name = labels[0];
        AddTail(&items, &nodes[0]);
    }
    for (i = 0; i < n; i++) {
        char name[80], detail[120];
        am_text_from_utf8(places[i].name, name, sizeof name, am_codeset());
        am_text_from_utf8(places[i].detail, detail, sizeof detail, am_codeset());
        snprintf(labels[i], sizeof labels[i], detail[0] ? "%s - %s" : "%s", name, detail);
        nodes[i].ln_Name = labels[i];
        AddTail(&items, &nodes[i]);
    }
    nplaces = n;
    GT_SetGadgetAttrs(list_g, sw, NULL, GTLV_Labels, AM_TAG(&items), GTLV_Top, 0, GTLV_Selected, ~0UL, TAG_DONE);
}

int am_searchwin_open(struct Window *parent)
{
    struct Screen *scr = parent->WScreen;
    struct NewGadget ng;
    struct Gadget *g;
    int fh = scr->RastPort.TxHeight, bt = scr->WBorTop + fh + 1, width = 420, lw, rows = 8;
    if (sw) { WindowToFront(sw); ActivateWindow(sw); return 0; }
    vi = GetVisualInfo(scr, TAG_DONE);
    if (!vi) return -1;
    lw = TextLength(&scr->RastPort, (STRPTR)T(MSG_SEARCH_LABEL), strlen(T(MSG_SEARCH_LABEL)));
    memset(&ng, 0, sizeof ng);
    ng.ng_VisualInfo = vi;
    ng.ng_TextAttr = scr->Font;
    g = CreateContext(&glist);
    ng.ng_LeftEdge = 12 + lw + 8; ng.ng_TopEdge = bt + 6; ng.ng_Width = width - ng.ng_LeftEdge - 12;
    ng.ng_Height = fh + 6; ng.ng_GadgetText = (STRPTR)T(MSG_SEARCH_LABEL); ng.ng_GadgetID = G_TEXT;
    ng.ng_Flags = PLACETEXT_LEFT;
    edit_hook.h_Entry = (HOOKFUNC)HookEntry;
    edit_hook.h_SubEntry = (HOOKFUNC)edit_fn;
    g = text_g = CreateGadget(STRING_KIND, g, &ng, GTST_MaxChars, QMAX, GTST_String, AM_TAG(typed),
                              GTST_EditHook, AM_TAG(&edit_hook), TAG_DONE);
    ng.ng_LeftEdge = 12; ng.ng_TopEdge += fh + 12; ng.ng_Width = width - 24; ng.ng_Height = rows * (fh + 2) + 4;
    ng.ng_GadgetText = NULL; ng.ng_GadgetID = G_LIST; ng.ng_Flags = 0;
    items.lh_Head = (struct Node *)&items.lh_Tail; items.lh_Tail = NULL; items.lh_TailPred = (struct Node *)&items.lh_Head;
    g = list_g = CreateGadget(LISTVIEW_KIND, g, &ng, GTLV_Labels, AM_TAG(&items), GTLV_ShowSelected, 0, TAG_DONE);
    if (g) sw = OpenWindowTags(NULL, WA_PubScreen, AM_TAG(scr), WA_Title, AM_TAG(T(MSG_SEARCH_TITLE)),
                               WA_Left, parent->LeftEdge + 40, WA_Top, parent->TopEdge + 30,
                               WA_InnerWidth, width, WA_InnerHeight, ng.ng_TopEdge + ng.ng_Height + 8 - scr->WBorTop - fh - 1,
                               WA_Gadgets, AM_TAG(glist), WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_CloseGadget, TRUE,
                               WA_Activate, TRUE, WA_AutoAdjust, TRUE,
                               WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_REFRESHWINDOW | IDCMP_GADGETUP | IDCMP_INTUITICKS |
                                         IDCMP_VANILLAKEY | IDCMP_RAWKEY | LISTVIEWIDCMP | STRINGIDCMP,
                               TAG_DONE);
    if (!sw) { am_searchwin_close(); return -1; }
    GT_RefreshWindow(sw, NULL);
    ActivateGadget(text_g, sw, NULL);
    nplaces = 0;
    idle = 0;
    dirty = 0;
    sent[0] = 0;
    return 0;
}

void am_searchwin_close(void)
{
    if (sw) CloseWindow(sw);
    sw = NULL;
    FreeGadgets(glist);
    glist = NULL;
    if (vi) FreeVisualInfo(vi);
    vi = NULL;
}

ULONG am_searchwin_sigmask(void) { return sw ? 1UL << sw->UserPort->mp_SigBit : 0; }

void am_searchwin_results(const char *q_utf8, const am_place *p, int n)
{
    if (!sw || strcmp(q_utf8, sent)) return;   /* an older answer: the user typed on */
    if (n > 0) memcpy(places, p, n * sizeof *p);
    if (n < 0) set_list(0, T(MSG_SEARCH_FAIL));
    else if (n == 0) set_list(0, T(MSG_SEARCH_NONE));
    else set_list(n, NULL);
}

static const char *current(void)
{
    STRPTR s = NULL;
    GT_GetGadgetAttrs(text_g, sw, NULL, GTST_String, AM_TAG(&s), TAG_DONE);
    return s ? (const char *)s : "";
}

static int ask(char *q, int qmax)
{
    char u[3 * QMAX + 1];
    am_text_to_utf8(typed, u, sizeof u, am_codeset());
    if (strlen(typed) < MIN_CHARS || !strcmp(u, sent)) return AM_SW_NONE;
    strcpy(sent, u);
    strncpy(q, u, qmax - 1);
    q[qmax - 1] = 0;
    set_list(0, T(MSG_SEARCH_WAIT));
    return AM_SW_QUERY;
}

int am_searchwin_handle(char *q, int qmax, am_place *pick)
{
    struct IntuiMessage *im;
    int result = AM_SW_NONE, chosen = -1, closed = 0;
    if (!sw) return AM_SW_NONE;
    while ((im = GT_GetIMsg(sw->UserPort)) != NULL) {
        ULONG cls = im->Class;
        UWORD code = im->Code;
        struct Gadget *gad = (struct Gadget *)im->IAddress;
        GT_ReplyIMsg(im);
        switch (cls) {
        case IDCMP_CLOSEWINDOW: closed = 1; break;
        case IDCMP_REFRESHWINDOW: GT_BeginRefresh(sw); GT_EndRefresh(sw, TRUE); break;
        case IDCMP_VANILLAKEY:
            if (code == 27) closed = 1;
            else if (code == 13 && nplaces > 0) chosen = 0;
            else ActivateGadget(text_g, sw, NULL);   /* typing goes into the field */
            break;
        case IDCMP_INTUITICKS:
            /* GadTools reports a string gadget only on Return: watch its text instead */
            if (strcmp(current(), typed)) { strcpy(typed, current()); idle = 0; dirty = 1; }
            else if (dirty && ++idle >= TICKS_WAIT) { dirty = 0; if (result == AM_SW_NONE) result = ask(q, qmax); }
            break;
        case IDCMP_GADGETUP:
            if (gad->GadgetID == G_LIST) { if ((int)code < nplaces) chosen = code; }
            else if (gad->GadgetID == G_TEXT && code == 27) closed = 1;   /* Esc while typing */
            else if (gad->GadgetID == G_TEXT) {
                strcpy(typed, current());
                dirty = 0;
                {
                    char u[3 * QMAX + 1];
                    am_text_to_utf8(typed, u, sizeof u, am_codeset());
                    if (nplaces > 0 && code != 9 && !strcmp(u, sent)) chosen = 0;   /* Return takes the first suggestion */
                    else if (result == AM_SW_NONE) result = ask(q, qmax);
                }
                if (code != 9 && chosen < 0) ActivateGadget(text_g, sw, NULL);
            }
            break;
        }
    }
    if (chosen >= 0) {
        *pick = places[chosen];
        am_searchwin_close();
        return AM_SW_PICK;
    }
    if (closed) { am_searchwin_close(); return AM_SW_CLOSED; }
    return result;
}
