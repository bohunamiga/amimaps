#ifndef AM_COMPAT_H
#define AM_COMPAT_H

#include <exec/types.h>

/* 64-bit AROS (and AmigaOS 4) store tag values and ReadArgs results in
   pointer-sized fields (IPTR/SIPTR); 32-bit AmigaOS uses ULONG/LONG. */
#if defined(__LP64__) || defined(__aarch64__) || defined(__x86_64__)
#define AM_64BIT 1
typedef IPTR am_tag_t;
typedef SIPTR am_arg_t;
#else
#define AM_64BIT 0
typedef ULONG am_tag_t;
typedef LONG am_arg_t;
#endif

#define AM_TAG(x) ((am_tag_t)(x))

#endif
