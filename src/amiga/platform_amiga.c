#include <exec/execbase.h>
#include <devices/timer.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/timer.h>
#include "core/platform.h"

struct Device *TimerBase;
static struct timerequest timer_io;

int am_mkdir(const char *path)
{
    BPTR lock = CreateDir((CONST_STRPTR)path);
    if (lock) { UnLock(lock); return 0; }
    return IoErr() == ERROR_OBJECT_EXISTS ? 0 : -1;
}

uint32_t am_now(void)
{
    struct DateStamp ds;
    DateStamp(&ds);
    return (uint32_t)ds.ds_Days * 86400u + (uint32_t)ds.ds_Minute * 60u + (uint32_t)ds.ds_Tick / TICKS_PER_SECOND;
}

/* GetSysTime() is safe from any task once the device is open. The main process calls am_ms()
   once at start-up, before other processes exist; the device stays open. */
uint32_t am_ms(void)
{
    struct timeval tv;
    if (!TimerBase && OpenDevice((CONST_STRPTR)TIMERNAME, UNIT_MICROHZ, (struct IORequest *)&timer_io, 0) == 0)
        TimerBase = timer_io.tr_node.io_Device;
    if (!TimerBase) return 0;
    GetSysTime(&tv);
    return (uint32_t)(tv.tv_secs * 1000u + tv.tv_micro / 1000u);
}
