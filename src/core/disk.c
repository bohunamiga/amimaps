#include <stdio.h>
#include <string.h>
#include "core/disk.h"
#include "core/platform.h"

#define HDR 72
#define FILE_SIZE (HDR + 65536L)

static void path_of(char *buf, int cap, const char *root, const am_tile_id *id, const char *ext)
{
    snprintf(buf, cap, "%s/%d/%ld/%ld.%s", root, id->z, (long)id->x, (long)id->y, ext);
}

static int parse_hdr(const uint8_t *h, am_tile_meta *m)
{
    if (memcmp(h, "AMT1", 4) != 0) return -1;
    m->fetched = (uint32_t)h[4] << 24 | (uint32_t)h[5] << 16 | (uint32_t)h[6] << 8 | h[7];
    memcpy(m->etag, h + 8, 64);
    m->etag[63] = 0;
    return 0;
}

static int read_tile(const char *root, const am_tile_id *id, uint8_t *px, am_tile_meta *meta)
{
    char path[128];
    static uint8_t hdr[HDR];
    FILE *f;
    int ok;
    path_of(path, sizeof path, root, id, "amt");
    f = fopen(path, "rb");
    if (!f) return -1;
    ok = fread(hdr, 1, HDR, f) == HDR && parse_hdr(hdr, meta) == 0;
    if (ok && px) ok = fread(px, 1, 65536, f) == 65536;
    fclose(f);
    return ok ? 0 : -1;
}

int am_disk_load(const char *root, const am_tile_id *id, uint8_t px[65536], am_tile_meta *meta)
{
    return read_tile(root, id, px, meta);
}

int am_disk_load_meta(const char *root, const am_tile_id *id, am_tile_meta *meta)
{
    return read_tile(root, id, NULL, meta);
}

int am_disk_save(const char *root, const am_tile_id *id, const uint8_t px[65536], const am_tile_meta *meta)
{
    char path[128], tmp[128];
    uint8_t hdr[HDR];
    FILE *f;
    int ok, i;
    snprintf(path, sizeof path, "%s", root);
    am_mkdir(path);
    snprintf(path, sizeof path, "%s/%d", root, id->z);
    am_mkdir(path);
    snprintf(path, sizeof path, "%s/%d/%ld", root, id->z, (long)id->x);
    am_mkdir(path);
    memcpy(hdr, "AMT1", 4);
    hdr[4] = (uint8_t)(meta->fetched >> 24); hdr[5] = (uint8_t)(meta->fetched >> 16);
    hdr[6] = (uint8_t)(meta->fetched >> 8); hdr[7] = (uint8_t)meta->fetched;
    memset(hdr + 8, 0, 64);
    for (i = 0; i < 63 && meta->etag[i]; i++) hdr[8 + i] = (uint8_t)meta->etag[i];
    path_of(tmp, sizeof tmp, root, id, "tmp");
    path_of(path, sizeof path, root, id, "amt");
    f = fopen(tmp, "wb");
    if (!f) return -1;
    ok = fwrite(hdr, 1, HDR, f) == HDR && fwrite(px, 1, 65536, f) == 65536;
    ok = (fclose(f) == 0) && ok;
    if (!ok) { remove(tmp); return -1; }
    remove(path);                       /* AmigaDOS Rename() does not replace */
    if (rename(tmp, path) != 0) { remove(tmp); return -1; }
    return 0;
}

int am_disk_touch(const char *root, const am_tile_id *id, uint32_t fetched)
{
    char path[128];
    uint8_t b[4];
    am_tile_meta m;
    FILE *f;
    int ok;
    if (am_disk_load_meta(root, id, &m) != 0) return -1;
    path_of(path, sizeof path, root, id, "amt");
    f = fopen(path, "r+b");
    if (!f) return -1;
    b[0] = (uint8_t)(fetched >> 24); b[1] = (uint8_t)(fetched >> 16); b[2] = (uint8_t)(fetched >> 8); b[3] = (uint8_t)fetched;
    ok = fseek(f, 4, SEEK_SET) == 0 && fwrite(b, 1, 4, f) == 4;
    ok = (fclose(f) == 0) && ok;
    return ok ? 0 : -1;
}

int am_tile_fresh(const am_tile_meta *m, uint32_t now)
{
    return now - m->fetched < AM_TILE_TTL;
}
