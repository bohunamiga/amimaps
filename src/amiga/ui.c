#include <string.h>
#include <exec/memory.h>
#include <intuition/intuition.h>
#include <libraries/asl.h>
#include <libraries/gadtools.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/gadtools.h>
#include <proto/asl.h>
#include <proto/graphics.h>
#include "amiga/ui.h"
#include "amiga/compat.h"
#include "amiga/strings.h"

struct Library *AslBase;

int am_ui_file(struct Window *w, const char *title, int save, int drawers_only, char *path, int max)
{
    struct FileRequester *fr;
    char drawer[256], file[108];
    int ok = 0;
    if (!AslBase && !(AslBase = OpenLibrary((CONST_STRPTR)"asl.library", 39))) return 0;
    /* start in the drawer of the current path */
    strncpy(drawer, path, sizeof drawer - 1);
    drawer[sizeof drawer - 1] = 0;
    file[0] = 0;
    if (!drawers_only && *path) {
        char *p = (char *)FilePart((CONST_STRPTR)drawer);
        strncpy(file, p, sizeof file - 1);
        file[sizeof file - 1] = 0;
        *p = 0;
    }
    fr = AllocAslRequestTags(ASL_FileRequest,
                             ASLFR_Window, AM_TAG(w), ASLFR_SleepWindow, TRUE,
                             ASLFR_TitleText, AM_TAG(title),
                             ASLFR_InitialDrawer, AM_TAG(drawer), ASLFR_InitialFile, AM_TAG(file),
                             ASLFR_DoSaveMode, save, ASLFR_DrawersOnly, drawers_only,
                             ASLFR_DoPatterns, !drawers_only, ASLFR_InitialPattern, AM_TAG("#?.gpx"),
                             ASLFR_RejectIcons, TRUE, TAG_DONE);
    if (!fr) return 0;
    if (AslRequest(fr, NULL)) {
        strncpy(path, (char *)fr->fr_Drawer, max - 1);
        path[max - 1] = 0;
        if (!drawers_only) {
            if (fr->fr_File[0]) ok = AddPart((STRPTR)path, fr->fr_File, max) != 0;
        } else ok = 1;
    }
    FreeAslRequest(fr);
    return ok;
}

int am_ui_ask(struct Window *w, const char *title, const char *text, const char *buttons)
{
    struct EasyStruct es;
    es.es_StructSize = sizeof es;
    es.es_Flags = 0;
    es.es_Title = (STRPTR)title;
    es.es_TextFormat = (STRPTR)"%s";
    es.es_GadgetFormat = (STRPTR)buttons;
    return EasyRequest(w, &es, NULL, AM_TAG(text));
}

void am_ui_busy(struct Window *w, int busy)
{
    SetWindowPointer(w, WA_BusyPointer, busy, WA_PointerDelay, TRUE, TAG_DONE);
}

enum { G_TEXT1 = 1, G_TEXT2, G_CHECK, G_OK, G_CANCEL };

int am_ui_form(struct Window *w, const char *title, const char *label1, char *text1,
               const char *label2, char *text2, int max, const char *check, int *checked)
{
    struct Screen *scr = w->WScreen;
    APTR vi = GetVisualInfo(scr, TAG_DONE);
    struct Gadget *glist = NULL, *g, *s1 = NULL, *s2 = NULL, *cb = NULL;
    struct NewGadget ng;
    struct Window *dw = NULL;
    int fh = scr->RastPort.TxHeight, lw = 0, row = fh + 8, y, width, height, result = -1;
    int bt = scr->WBorTop + fh + 1;
    if (!vi) return 0;
    lw = TextLength(&scr->RastPort, (STRPTR)label1, strlen(label1));
    if (label2) { int l = TextLength(&scr->RastPort, (STRPTR)label2, strlen(label2)); if (l > lw) lw = l; }
    width = lw + 260 + 24;
    height = bt + row * ((label2 ? 2 : 1) + (check ? 1 : 0) + 1) + 12 + scr->WBorBottom;
    memset(&ng, 0, sizeof ng);
    ng.ng_VisualInfo = vi;
    ng.ng_TextAttr = scr->Font;
    g = CreateContext(&glist);
    y = bt + 6;
    ng.ng_LeftEdge = 12 + lw + 8; ng.ng_TopEdge = y; ng.ng_Width = 260; ng.ng_Height = fh + 6;
    ng.ng_GadgetText = (STRPTR)label1; ng.ng_GadgetID = G_TEXT1; ng.ng_Flags = PLACETEXT_LEFT;
    g = s1 = CreateGadget(STRING_KIND, g, &ng, GTST_String, AM_TAG(text1), GTST_MaxChars, max - 1, TAG_DONE);
    if (label2) {
        y += row;
        ng.ng_TopEdge = y; ng.ng_GadgetText = (STRPTR)label2; ng.ng_GadgetID = G_TEXT2;
        g = s2 = CreateGadget(STRING_KIND, g, &ng, GTST_String, AM_TAG(text2), GTST_MaxChars, max - 1, TAG_DONE);
    }
    if (check) {
        y += row;
        ng.ng_TopEdge = y; ng.ng_Width = 26; ng.ng_Height = fh + 4; ng.ng_GadgetText = (STRPTR)check;
        ng.ng_GadgetID = G_CHECK; ng.ng_Flags = PLACETEXT_RIGHT;
        g = cb = CreateGadget(CHECKBOX_KIND, g, &ng, GTCB_Checked, *checked, GTCB_Scaled, TRUE, TAG_DONE);
    }
    y += row + 4;
    ng.ng_TopEdge = y; ng.ng_Height = fh + 6; ng.ng_Width = 90; ng.ng_Flags = PLACETEXT_IN;
    ng.ng_LeftEdge = 12; ng.ng_GadgetText = (STRPTR)T(MSG_OK); ng.ng_GadgetID = G_OK;
    g = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
    ng.ng_LeftEdge = width - 12 - 90; ng.ng_GadgetText = (STRPTR)T(MSG_CANCEL); ng.ng_GadgetID = G_CANCEL;
    g = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
    if (g) dw = OpenWindowTags(NULL, WA_PubScreen, AM_TAG(scr), WA_Title, AM_TAG(title),
                               WA_Left, w->LeftEdge + (w->Width - width) / 2, WA_Top, w->TopEdge + 40,
                               WA_Width, width, WA_Height, height + 6, WA_Gadgets, AM_TAG(glist),
                               WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_CloseGadget, TRUE, WA_Activate, TRUE,
                               WA_RMBTrap, TRUE,
                               WA_IDCMP, IDCMP_GADGETUP | IDCMP_CLOSEWINDOW | IDCMP_VANILLAKEY | IDCMP_REFRESHWINDOW | BUTTONIDCMP,
                               TAG_DONE);
    if (dw) {
        struct Requester block;
        InitRequester(&block);
        Request(&block, w);   /* blocks input to the map window */
        GT_RefreshWindow(dw, NULL);
        ActivateGadget(s1, dw, NULL);
        while (result < 0) {
            struct IntuiMessage *im;
            WaitPort(dw->UserPort);
            while (result < 0 && (im = GT_GetIMsg(dw->UserPort)) != NULL) {
                ULONG cls = im->Class;
                UWORD code = im->Code;
                struct Gadget *gad = (struct Gadget *)im->IAddress;
                GT_ReplyIMsg(im);
                if (cls == IDCMP_CLOSEWINDOW) result = 0;
                else if (cls == IDCMP_REFRESHWINDOW) { GT_BeginRefresh(dw); GT_EndRefresh(dw, TRUE); }
                else if (cls == IDCMP_VANILLAKEY && code == 27) result = 0;
                else if (cls == IDCMP_VANILLAKEY && code == 13) result = 1;
                else if (cls == IDCMP_GADGETUP) {
                    if (gad->GadgetID == G_OK) result = 1;
                    else if (gad->GadgetID == G_CANCEL) result = 0;
                    else if (gad->GadgetID == G_TEXT1 && s2 && code != 9) ActivateGadget(s2, dw, NULL);
                    else if ((gad->GadgetID == G_TEXT1 || gad->GadgetID == G_TEXT2) && code != 9) result = 1;
                }
            }
        }
        if (result == 1) {
            STRPTR p;
            GT_GetGadgetAttrs(s1, dw, NULL, GTST_String, AM_TAG(&p), TAG_DONE);
            strncpy(text1, (char *)p, max - 1); text1[max - 1] = 0;
            if (s2) {
                GT_GetGadgetAttrs(s2, dw, NULL, GTST_String, AM_TAG(&p), TAG_DONE);
                strncpy(text2, (char *)p, max - 1); text2[max - 1] = 0;
            }
            if (cb) *checked = (cb->Flags & GFLG_SELECTED) != 0;
        }
        EndRequest(&block, w);
        CloseWindow(dw);
    }
    FreeGadgets(glist);
    FreeVisualInfo(vi);
    return result == 1;
}
