#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "core/png.h"

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

static int paeth(int a, int b, int c)
{
    int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    if (pa <= pb && pa <= pc) return a;
    return pb <= pc ? b : c;
}

/* Reverses PNG filters in place; raw holds h rows of (1 + stride) bytes. */
static int unfilter(uint8_t *raw, int h, long stride, int bpp)
{
    uint8_t *prev = NULL;
    int y;
    long i;
    for (y = 0; y < h; y++) {
        uint8_t *row = raw + y * (stride + 1);
        uint8_t f = row[0], *c = row + 1;
        switch (f) {
        case 0: break;
        case 1: for (i = bpp; i < stride; i++) c[i] += c[i - bpp]; break;
        case 2: if (prev) for (i = 0; i < stride; i++) c[i] += prev[i]; break;
        case 3:
            for (i = 0; i < stride; i++)
                c[i] += ((i >= bpp ? c[i - bpp] : 0) + (prev ? prev[i] : 0)) >> 1;
            break;
        case 4:
            for (i = 0; i < stride; i++)
                c[i] += paeth(i >= bpp ? c[i - bpp] : 0, prev ? prev[i] : 0, (prev && i >= bpp) ? prev[i - bpp] : 0);
            break;
        default: return -1;
        }
        prev = c;
    }
    return 0;
}

int am_png_decode(const uint8_t *data, long len, am_png *out)
{
    static const uint8_t sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    int depth = 0, ctype = -1, channels, bpp, y, rc = AM_PNG_EFORMAT, ended = 0;
    long pos = 8, stride = 0, rawlen = 0, x;
    uint8_t *raw = NULL;
    z_stream zs;

    memset(out, 0, sizeof *out);
    memset(&zs, 0, sizeof zs);
    if (len < 8 + 25 || memcmp(data, sig, 8) != 0) return AM_PNG_EFORMAT;

    while (pos + 12 <= len) {
        uint32_t clen = be32(data + pos);
        const uint8_t *type = data + pos + 4, *cd = data + pos + 8;
        if (clen > (uint32_t)(len - pos - 12)) goto fail;   /* truncated chunk */
        if (!memcmp(type, "IHDR", 4)) {
            if (clen < 13) goto fail;
            out->w = (int)be32(cd); out->h = (int)be32(cd + 4);
            depth = cd[8]; ctype = cd[9];
            if (cd[12] != 0 || depth == 16) { rc = AM_PNG_EUNSUP; goto fail; }
            if (out->w <= 0 || out->h <= 0 || out->w > 4096 || out->h > 4096) goto fail;
            channels = ctype == 2 ? 3 : ctype == 6 ? 4 : ctype == 4 ? 2 : 1;
            if (ctype == 4 || (ctype != 3 && depth != 8)) { rc = AM_PNG_EUNSUP; goto fail; }
            stride = ((long)out->w * channels * depth + 7) / 8;
            rawlen = (stride + 1) * out->h;
            raw = malloc(rawlen);
            if (!raw || inflateInit(&zs) != Z_OK) { rc = AM_PNG_ENOMEM; goto fail; }
            zs.next_out = raw; zs.avail_out = (uInt)rawlen;
        } else if (!memcmp(type, "PLTE", 4)) {
            out->npal = (int)(clen / 3 > 256 ? 256 : clen / 3);
            memcpy(out->pal, cd, out->npal * 3);
        } else if (!memcmp(type, "IDAT", 4)) {
            int zr;
            if (!raw || ended) goto fail;
            zs.next_in = (Bytef *)cd; zs.avail_in = clen;
            zr = inflate(&zs, Z_NO_FLUSH);
            if (zr == Z_STREAM_END) ended = 1;
            else if (zr != Z_OK && zr != Z_BUF_ERROR) goto fail;
        } else if (!memcmp(type, "IEND", 4)) break;
        pos += 12 + clen;
    }
    if (!ended || zs.total_out != (uLong)rawlen) goto fail;
    if (ctype == 3 && out->npal == 0) goto fail;
    bpp = ctype == 2 ? 3 : ctype == 6 ? 4 : 1;
    if (unfilter(raw, out->h, stride, bpp)) goto fail;

    out->indexed = ctype == 3;
    out->pix = malloc((long)out->w * out->h * (out->indexed ? 1 : 3));
    if (!out->pix) { rc = AM_PNG_ENOMEM; goto fail; }
    for (y = 0; y < out->h; y++) {
        const uint8_t *s = raw + y * (stride + 1) + 1;
        uint8_t *d = out->pix + (long)y * out->w * (out->indexed ? 1 : 3);
        if (ctype == 3 && depth == 8) memcpy(d, s, out->w);
        else if (ctype == 3) {
            int per = 8 / depth, mask = (1 << depth) - 1;
            for (x = 0; x < out->w; x++)
                d[x] = (s[x / per] >> ((per - 1 - x % per) * depth)) & mask;
        } else if (ctype == 2) memcpy(d, s, out->w * 3);
        else if (ctype == 0)
            for (x = 0; x < out->w; x++) d[x * 3] = d[x * 3 + 1] = d[x * 3 + 2] = s[x];
        else /* 6: RGBA over white */
            for (x = 0; x < out->w; x++) {
                unsigned a = s[x * 4 + 3], k;
                for (k = 0; k < 3; k++)
                    d[x * 3 + k] = (uint8_t)((s[x * 4 + k] * a + 255u * (255u - a) + 127u) / 255u);
            }
    }
    inflateEnd(&zs);
    free(raw);
    return AM_PNG_OK;
fail:
    if (raw) inflateEnd(&zs);
    free(raw);
    free(out->pix);
    out->pix = NULL;
    return rc;
}

void am_png_free(am_png *p)
{
    free(p->pix);
    p->pix = NULL;
}
