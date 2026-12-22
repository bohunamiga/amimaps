/* Inject - feeds mouse and keyboard events into input.device, for scripted tests in an emulator
   that cannot take input from the host.
     Inject POS X Y              pointer to (X, Y) on the front screen
     Inject CLICK X Y            left click there
     Inject DCLICK X Y           double click
     Inject DRAG X1 Y1 X2 Y2 N   press at (X1, Y1), move in N steps to (X2, Y2), release
     Inject MENU TX TY IX IY X Y  right button at the menu title TX TY, via IX IY to X Y, release
     Inject LDOWN X Y / LPOS X Y / LUP X Y   left button, step by step (drag with keys in between)
     Inject RDOWN X Y / RPOS X Y / RUP X Y   right button down / move with it held / move and up
     Inject KEY CODE [QUAL]      raw key down + up (hex or decimal, e.g. 0x7A = wheel up; QUAL 0x80 = right Amiga)
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <exec/memory.h>
#include <devices/input.h>
#include <devices/inputevent.h>
#include <intuition/intuitionbase.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>

static struct MsgPort *port;
static struct IOStdReq *io;

static void send(struct InputEvent *ie)
{
    io->io_Command = IND_WRITEEVENT;
    io->io_Data = ie;
    io->io_Length = sizeof *ie;
    DoIO((struct IORequest *)io);
}

static int rheld, lheld;   /* right button held: pointer moves must say so, or Intuition closes the menu */

static void pos(int x, int y)
{
    struct InputEvent ie;
    struct IEPointerPixel pp;
    memset(&ie, 0, sizeof ie);
    ie.ie_Qualifier = (rheld ? IEQUALIFIER_RBUTTON : 0) | (lheld ? IEQUALIFIER_LEFTBUTTON : 0);
    pp.iepp_Screen = IntuitionBase->FirstScreen;
    pp.iepp_Position.X = x;
    pp.iepp_Position.Y = y;
    ie.ie_Class = IECLASS_NEWPOINTERPOS;
    ie.ie_SubClass = IESUBCLASS_PIXEL;
    ie.ie_EventAddress = &pp;
    send(&ie);
}

static void button(int down)
{
    struct InputEvent ie;
    memset(&ie, 0, sizeof ie);
    ie.ie_Class = IECLASS_RAWMOUSE;
    ie.ie_Code = down ? IECODE_LBUTTON : IECODE_LBUTTON | IECODE_UP_PREFIX;
    ie.ie_Qualifier = down ? IEQUALIFIER_LEFTBUTTON | IEQUALIFIER_RELATIVEMOUSE : IEQUALIFIER_RELATIVEMOUSE;
    send(&ie);
}

static void rbutton(int down)
{
    struct InputEvent ie;
    memset(&ie, 0, sizeof ie);
    ie.ie_Class = IECLASS_RAWMOUSE;
    ie.ie_Code = down ? IECODE_RBUTTON : IECODE_RBUTTON | IECODE_UP_PREFIX;
    ie.ie_Qualifier = down ? IEQUALIFIER_RBUTTON | IEQUALIFIER_RELATIVEMOUSE : IEQUALIFIER_RELATIVEMOUSE;
    send(&ie);
}

static void key(int code, int qual)
{
    struct InputEvent ie;
    memset(&ie, 0, sizeof ie);
    ie.ie_Class = IECLASS_RAWKEY;
    ie.ie_Qualifier = qual;
    ie.ie_Code = code;
    send(&ie);
    ie.ie_Code = code | IECODE_UP_PREFIX;
    send(&ie);
}

int main(int argc, char **argv)
{
    int rc = 0;
    if (argc < 2) { printf("Usage: Inject POS|CLICK|DCLICK|DRAG|KEY ...\n"); return 5; }
    port = CreateMsgPort();
    io = port ? (struct IOStdReq *)CreateIORequest(port, sizeof *io) : NULL;
    if (!io || OpenDevice((CONST_STRPTR)"input.device", 0, (struct IORequest *)io, 0) != 0) {
        printf("Inject: no input.device\n");
        return 20;
    }
    if (!strcmp(argv[1], "POS") && argc == 4) pos(atoi(argv[2]), atoi(argv[3]));
    else if (!strcmp(argv[1], "CLICK") && argc == 4) {
        pos(atoi(argv[2]), atoi(argv[3])); Delay(2); button(1); Delay(2); button(0);
    } else if (!strcmp(argv[1], "DCLICK") && argc == 4) {
        pos(atoi(argv[2]), atoi(argv[3])); Delay(2);
        button(1); Delay(1); button(0); Delay(4); button(1); Delay(1); button(0);
    } else if (!strcmp(argv[1], "DRAG") && argc == 7) {
        int x1 = atoi(argv[2]), y1 = atoi(argv[3]), x2 = atoi(argv[4]), y2 = atoi(argv[5]), n = atoi(argv[6]), i;
        if (n < 1) n = 1;
        pos(x1, y1); Delay(2); button(1);
        for (i = 1; i <= n; i++) { Delay(1); pos(x1 + (x2 - x1) * i / n, y1 + (y2 - y1) * i / n); }
        Delay(2); button(0);
    } else if (!strcmp(argv[1], "LDOWN") && argc == 4) {
        pos(atoi(argv[2]), atoi(argv[3])); Delay(2); button(1);
    } else if (!strcmp(argv[1], "LPOS") && argc == 4) {
        lheld = 1; pos(atoi(argv[2]), atoi(argv[3]));
    } else if (!strcmp(argv[1], "LUP") && argc == 4) {
        lheld = 1; pos(atoi(argv[2]), atoi(argv[3])); Delay(2); lheld = 0; button(0);
    } else if (!strcmp(argv[1], "RDOWN") && argc == 4) {
        pos(atoi(argv[2]), atoi(argv[3])); Delay(2); rbutton(1);
    } else if (!strcmp(argv[1], "RUP") && argc == 4) {
        rheld = 1; pos(atoi(argv[2]), atoi(argv[3])); Delay(5); rbutton(0);
    } else if (!strcmp(argv[1], "RPOS") && argc == 4) {
        rheld = 1; pos(atoi(argv[2]), atoi(argv[3]));
    } else if (!strcmp(argv[1], "MENU") && argc == 8) {
        /* right button at the menu title, over the item, then the sub-item x y, release */
        pos(atoi(argv[2]), atoi(argv[3])); Delay(2); rbutton(1); Delay(10);
        rheld = 1;
        pos(atoi(argv[4]), atoi(argv[5])); Delay(10);
        pos(atoi(argv[6]), atoi(argv[7])); Delay(10); rbutton(0);
    } else if (!strcmp(argv[1], "KEY") && argc >= 3) key((int)strtol(argv[2], NULL, 0), argc > 3 ? (int)strtol(argv[3], NULL, 0) : 0);
    else { printf("Inject: bad arguments\n"); rc = 5; }
    CloseDevice((struct IORequest *)io);
    DeleteIORequest((struct IORequest *)io);
    DeleteMsgPort(port);
    return rc;
}
