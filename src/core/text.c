#include "core/text.h"

/* Unicode code points of ISO-8859-2 bytes 0xA0..0xFF. */
static const unsigned short latin2[96] = {
    0x00A0, 0x0104, 0x02D8, 0x0141, 0x00A4, 0x013D, 0x015A, 0x00A7,
    0x00A8, 0x0160, 0x015E, 0x0164, 0x0179, 0x00AD, 0x017D, 0x017B,
    0x00B0, 0x0105, 0x02DB, 0x0142, 0x00B4, 0x013E, 0x015B, 0x02C7,
    0x00B8, 0x0161, 0x015F, 0x0165, 0x017A, 0x02DD, 0x017E, 0x017C,
    0x0154, 0x00C1, 0x00C2, 0x0102, 0x00C4, 0x0139, 0x0106, 0x00C7,
    0x010C, 0x00C9, 0x0118, 0x00CB, 0x011A, 0x00CD, 0x00CE, 0x010E,
    0x0110, 0x0143, 0x0147, 0x00D3, 0x00D4, 0x0150, 0x00D6, 0x00D7,
    0x0158, 0x016E, 0x00DA, 0x0170, 0x00DC, 0x00DD, 0x0162, 0x00DF,
    0x0155, 0x00E1, 0x00E2, 0x0103, 0x00E4, 0x013A, 0x0107, 0x00E7,
    0x010D, 0x00E9, 0x0119, 0x00EB, 0x011B, 0x00ED, 0x00EE, 0x010F,
    0x0111, 0x0144, 0x0148, 0x00F3, 0x00F4, 0x0151, 0x00F6, 0x00F7,
    0x0159, 0x016F, 0x00FA, 0x0171, 0x00FC, 0x00FD, 0x0163, 0x02D9,
};

static unsigned code_of(unsigned char b, int cs)
{
    return b < 0xA0 || cs == AM_CS_LATIN1 ? b : latin2[b - 0xA0];
}

static int byte_for(unsigned cp, int cs)
{
    int i;
    if (cp < 0xA0) return cp >= 0x80 ? '?' : (int)cp;   /* C1 controls never come from a keyboard */
    if (cs == AM_CS_LATIN1) return cp < 0x100 ? (int)cp : '?';
    for (i = 0; i < 96; i++) if (latin2[i] == cp) return 0xA0 + i;
    return '?';
}

int am_text_from_utf8(const char *in, char *out, int max, int cs)
{
    const unsigned char *s = (const unsigned char *)in;
    int n = 0;
    if (max <= 0) return 0;
    while (*s && n < max - 1) {
        unsigned cp = *s, len = 1, k;
        if (cp >= 0xF0) { len = 4; cp &= 0x07; }
        else if (cp >= 0xE0) { len = 3; cp &= 0x0F; }
        else if (cp >= 0xC0) { len = 2; cp &= 0x1F; }
        else if (cp >= 0x80) { s++; out[n++] = '?'; continue; }   /* stray byte: not UTF-8 */
        for (k = 1; k < len; k++) {
            if ((s[k] & 0xC0) != 0x80) break;
            cp = cp << 6 | (s[k] & 0x3F);
        }
        if (k < len) { s++; out[n++] = '?'; continue; }
        s += len;
        out[n++] = (char)byte_for(cp, cs);
    }
    out[n] = 0;
    return n;
}

int am_text_to_utf8(const char *in, char *out, int max, int cs)
{
    const unsigned char *s = (const unsigned char *)in;
    int n = 0;
    if (max <= 0) return 0;
    for (; *s; s++) {
        unsigned cp = code_of(*s, cs);
        int len = cp < 0x80 ? 1 : cp < 0x800 ? 2 : 3;
        if (n + len > max - 1) break;   /* whole characters only */
        if (len == 1) out[n++] = (char)cp;
        else if (len == 2) { out[n++] = (char)(0xC0 | cp >> 6); out[n++] = (char)(0x80 | (cp & 0x3F)); }
        else {
            out[n++] = (char)(0xE0 | cp >> 12);
            out[n++] = (char)(0x80 | (cp >> 6 & 0x3F));
            out[n++] = (char)(0x80 | (cp & 0x3F));
        }
    }
    out[n] = 0;
    return n;
}
