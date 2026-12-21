/* Kalms c2p1x1_8_c5_bm_040 (public domain), see c2p_bm_040.s. Chunky width: multiple of 32;
   offsx: multiple of 8. Writes straight into the BitMap: the caller makes sure the area is visible. */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

struct BitMap;

extern void c2p1x1_8_c5_bm_040(int chunkyx __asm("d0"), int chunkyy __asm("d1"), int offsx __asm("d2"), int offsy __asm("d3"), void* c2pscreen __asm("a0"), struct BitMap* bitmap __asm("a1"));

#ifdef __cplusplus
}
#endif
