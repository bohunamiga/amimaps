#include <stdio.h>
#include <stdlib.h>
#include "t.h"
#include "core/disk.h"

#define ROOT "build/tcache"

static uint8_t px[65536], back[65536];

static void reset(void) { if (system("rm -rf " ROOT) != 0) { /* ignore */ } }

void test_disk_roundtrip(void)
{
    am_tile_id id = { 12, 2287, 1348 };
    am_tile_meta m = { 1000, "\"abc123\"" }, m2;
    long i;
    FILE *f;
    reset();
    for (i = 0; i < 65536; i++) px[i] = (uint8_t)(i * 7);
    T_EQ_INT(am_disk_save(ROOT, &id, px, &m), 0);
    T_EQ_INT(am_disk_load(ROOT, &id, back, &m2), 0);
    T_EQ_MEM(px, back, 65536);
    T_EQ_INT(m2.fetched, 1000);
    T_ASSERT(strcmp(m2.etag, "\"abc123\"") == 0);
    f = fopen(ROOT "/12/2287/1348.amt", "rb");
    T_ASSERT(f != NULL);
    fseek(f, 0, SEEK_END);
    T_EQ_INT(ftell(f), 65608);
    fclose(f);
}

void test_disk_absent(void)
{
    am_tile_id id = { 3, 1, 1 };
    am_tile_meta m;
    reset();
    T_EQ_INT(am_disk_load(ROOT, &id, back, &m), -1);
    T_EQ_INT(am_disk_load_meta(ROOT, &id, &m), -1);
}

void test_disk_corrupt(void)
{
    am_tile_id id = { 12, 2287, 1348 };
    am_tile_meta m = { 1, "" };
    FILE *f;
    reset();
    T_EQ_INT(am_disk_save(ROOT, &id, px, &m), 0);
    f = fopen(ROOT "/12/2287/1348.amt", "wb");
    fwrite(px, 1, 100, f);
    fclose(f);
    T_EQ_INT(am_disk_load(ROOT, &id, back, &m), -1);
}

void test_disk_save_atomic(void)
{
    am_tile_id id = { 12, 2287, 1348 };
    am_tile_meta m = { 5, "x" }, m2;
    FILE *f;
    reset();
    T_EQ_INT(am_disk_save(ROOT, &id, px, &m), 0);
    m.fetched = 6;
    T_EQ_INT(am_disk_save(ROOT, &id, px, &m), 0);   /* overwrite */
    T_EQ_INT(am_disk_load_meta(ROOT, &id, &m2), 0);
    T_EQ_INT(m2.fetched, 6);
    f = fopen(ROOT "/12/2287/1348.tmp", "rb");
    T_ASSERT(f == NULL);
}

void test_disk_fresh(void)
{
    am_tile_meta m = { 1000, "" };
    T_EQ_INT(am_tile_fresh(&m, 1000 + 604799), 1);
    T_EQ_INT(am_tile_fresh(&m, 1000 + 604800), 0);
}

void test_disk_touch(void)
{
    am_tile_id id = { 12, 2287, 1348 };
    am_tile_meta m = { 5, "\"e\"" }, m2;
    reset();
    T_EQ_INT(am_disk_save(ROOT, &id, px, &m), 0);
    T_EQ_INT(am_disk_touch(ROOT, &id, 777), 0);
    T_EQ_INT(am_disk_load(ROOT, &id, back, &m2), 0);
    T_EQ_INT(m2.fetched, 777);
    T_ASSERT(strcmp(m2.etag, "\"e\"") == 0);
    T_EQ_MEM(px, back, 65536);
}
