/* 81 tiles in memory (pen numbers, 64 KB each), LRU, and stand-in tiles while the real one loads. */
#ifndef AM_STORE_H
#define AM_STORE_H
#include <stdint.h>
#include "core/geo.h"

#define AM_STORE_N 81

typedef struct { am_tile_id id; int used; uint32_t stamp; } am_slot;
typedef struct { am_slot s[AM_STORE_N]; uint8_t *mem; uint32_t clock; } am_store;

void     am_store_init(am_store *st, uint8_t *mem);  /* mem = AM_STORE_N * 65536 bytes */
uint8_t *am_store_get(am_store *st, const am_tile_id *id);
uint8_t *am_store_put(am_store *st, const am_tile_id *id, const am_tile_id *keep, int nkeep);

#define AM_COMP_EXACT    0
#define AM_COMP_PARENT   1   /* up to 3 levels up, nearest-neighbour upscale */
#define AM_COMP_CHILDREN 2   /* children one level down, 2x downscale, gaps as checker */
#define AM_COMP_CHECKER  3   /* 16x16 checker of grey_a / grey_b */
int am_store_compose(am_store *st, const am_tile_id *id, uint8_t grey_a, uint8_t grey_b, uint8_t out[65536]);
#endif
