#include <stdio.h>
#include "core/version.h"

unsigned long __stack = 65536;   /* swapped in by libnix (see Makefile) */

int main(void)
{
    printf("AmiMaps %s\n", AM_VERSION);
    return 0;
}
