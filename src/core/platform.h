/* Small platform layer: implemented in src/host (Linux, tests) and src/amiga. */
#ifndef AM_PLATFORM_H
#define AM_PLATFORM_H
#include <stdint.h>
int am_mkdir(const char *path);   /* 0 when created or already exists */
uint32_t am_now(void);            /* seconds since 1978-01-01 (Amiga epoch) */
uint32_t am_ms(void);             /* milliseconds from an arbitrary start, for measurements */

/* Files through the OS directly (dos.library on the Amiga): libnix stdio keeps one unlocked list
   of open files, so the main process must not use fopen() while the loader process does. */
typedef struct am_file am_file;
am_file *am_fopen(const char *path, int write);   /* write: create or truncate */
long am_fread(am_file *f, void *buf, long n);     /* bytes read, -1 on error */
long am_fwrite(am_file *f, const void *buf, long n);
int am_fseek(am_file *f, long pos);               /* absolute position, 0 ok */
long am_fsize(am_file *f);
int am_fclose(am_file *f);                        /* 0 ok (all data written) */
int am_freplace(const char *tmp, const char *path);   /* rename tmp over path, 0 ok */
int am_fremove(const char *path);                     /* a file or an empty drawer, 0 ok */
/* Calls fn for every entry of a drawer (do not delete inside fn); mtime in am_now() seconds.
   0 ok, -1 when the drawer cannot be read. */
int am_dir_list(const char *path, void (*fn)(void *ctx, const char *name, int is_dir, uint32_t mtime), void *ctx);
#endif
