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

#include <stdlib.h>
#include <dos/dos.h>

struct am_file { BPTR fh; int failed; };

am_file *am_fopen(const char *path, int write)
{
    am_file *f = malloc(sizeof *f);
    if (!f) return NULL;
    f->failed = 0;
    f->fh = Open((CONST_STRPTR)path, write ? MODE_NEWFILE : MODE_OLDFILE);
    if (!f->fh) { free(f); return NULL; }
    return f;
}

long am_fread(am_file *f, void *buf, long n) { return Read(f->fh, buf, n); }

long am_fwrite(am_file *f, const void *buf, long n)
{
    if (Write(f->fh, (APTR)buf, n) != n) { f->failed = 1; return -1; }
    return n;
}

int am_fseek(am_file *f, long pos) { return Seek(f->fh, pos, OFFSET_BEGINNING) < 0 ? -1 : 0; }

long am_fsize(am_file *f)
{
    long cur = Seek(f->fh, 0, OFFSET_END), end = Seek(f->fh, cur, OFFSET_BEGINNING);
    return end;
}

int am_fclose(am_file *f)
{
    int ok;
    if (!f) return -1;
    ok = Close(f->fh) && !f->failed;
    free(f);
    return ok ? 0 : -1;
}

/* Rename() does not replace an existing file on AmigaOS: delete the old one first. */
int am_freplace(const char *tmp, const char *path)
{
    DeleteFile((CONST_STRPTR)path);
    return Rename((CONST_STRPTR)tmp, (CONST_STRPTR)path) ? 0 : -1;
}

int am_fremove(const char *path) { return DeleteFile((CONST_STRPTR)path) ? 0 : -1; }

int am_dir_list(const char *path, void (*fn)(void *ctx, const char *name, int is_dir, uint32_t mtime), void *ctx)
{
    BPTR lock = Lock((CONST_STRPTR)path, ACCESS_READ);
    struct FileInfoBlock *fib;
    if (!lock) return -1;
    fib = AllocDosObject(DOS_FIB, NULL);
    if (fib && Examine(lock, fib) && fib->fib_DirEntryType > 0) {
        while (ExNext(lock, fib)) {
            const struct DateStamp *ds = &fib->fib_Date;
            fn(ctx, (const char *)fib->fib_FileName, fib->fib_DirEntryType > 0,
               (uint32_t)ds->ds_Days * 86400u + (uint32_t)ds->ds_Minute * 60u + (uint32_t)ds->ds_Tick / TICKS_PER_SECOND);
        }
    }
    if (fib) FreeDosObject(DOS_FIB, fib);
    UnLock(lock);
    return 0;
}
