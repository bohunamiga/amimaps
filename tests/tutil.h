#ifndef TUTIL_H
#define TUTIL_H
#include <stdint.h>
uint8_t *t_read_file(const char *path, long *len); /* malloc'd, NULL on error */
#endif
