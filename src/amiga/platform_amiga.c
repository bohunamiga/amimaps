#include <proto/dos.h>
#include "core/platform.h"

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
