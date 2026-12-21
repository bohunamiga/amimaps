#include <string.h>
#include "core/xml.h"

void am_xml_init(am_xml *x, const char *buf, long len)
{
    x->p = buf;
    x->end = buf + len;
    x->depth = 0;
    x->failed = 0;
    if (len >= 3 && (unsigned char)buf[0] == 0xEF && (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF)
        x->p += 3;
}

/* Finds needle in [p, end); returns pointer to its first char or NULL. */
static const char *find(const char *p, const char *end, const char *needle)
{
    size_t n = strlen(needle);
    for (; p + n <= end; p++)
        if (*p == needle[0] && memcmp(p, needle, n) == 0) return p;
    return NULL;
}

static am_xml_kind fail(am_xml *x, am_xml_tok *t)
{
    x->failed = 1;
    t->kind = AM_XML_ERROR;
    return AM_XML_ERROR;
}

static int name_char(char c)
{
    return c != ' ' && c != '\t' && c != '\r' && c != '\n' && c != '>' && c != '/' && c != '=';
}

am_xml_kind am_xml_next(am_xml *x, am_xml_tok *t)
{
    const char *p = x->p, *q;
    memset(t, 0, sizeof *t);
    if (x->failed) return fail(x, t);
    if (p >= x->end) { t->kind = AM_XML_END; return AM_XML_END; }
    t->start = p;
    if (*p != '<') {
        q = memchr(p, '<', x->end - p);
        if (!q) q = x->end;
        t->stop = x->p = q;
        t->kind = AM_XML_TEXT;
        return AM_XML_TEXT;
    }
    if (x->end - p >= 4 && memcmp(p, "<!--", 4) == 0) q = find(p + 4, x->end, "-->"), q = q ? q + 3 : NULL;
    else if (x->end - p >= 9 && memcmp(p, "<![CDATA[", 9) == 0) q = find(p + 9, x->end, "]]>"), q = q ? q + 3 : NULL;
    else if (x->end - p >= 2 && (p[1] == '?' || p[1] == '!')) {
        q = memchr(p, '>', x->end - p);
        q = q ? q + 1 : NULL;
    } else {
        /* element tag: find '>' outside quotes */
        char quote = 0;
        const char *n;
        int close = p + 1 < x->end && p[1] == '/';
        for (q = p + 1; q < x->end; q++) {
            if (quote) { if (*q == quote) quote = 0; }
            else if (*q == '"' || *q == '\'') quote = *q;
            else if (*q == '>') break;
        }
        if (q >= x->end) return fail(x, t);
        n = p + 1 + close;
        t->name = n;
        while (n < q && name_char(*n)) n++;
        t->name_len = (int)(n - t->name);
        if (t->name_len == 0) return fail(x, t);
        t->attrs = n;
        t->attrs_len = (int)(q - n);
        t->stop = x->p = q + 1;
        if (close) {
            if (x->depth == 0) return fail(x, t);
            x->depth--;
            t->kind = AM_XML_CLOSE;
        } else if (q[-1] == '/') {
            t->attrs_len--;
            t->kind = AM_XML_EMPTY;
        } else {
            x->depth++;
            t->kind = AM_XML_OPEN;
        }
        return t->kind;
    }
    if (!q) return fail(x, t);
    t->stop = x->p = q;
    t->kind = AM_XML_OTHER;
    return AM_XML_OTHER;
}

int am_xml_unescape(const char *s, int n, char *out, int max)
{
    int i = 0, o = 0;
    if (max <= 0) return 0;
    while (i < n && o < max - 1) {
        if (s[i] == '&') {
            const char *semi = memchr(s + i, ';', n - i);
            int len = semi ? (int)(semi - (s + i)) + 1 : 0;
            unsigned long c = 0;
            int ok = 1;
            if (len == 5 && memcmp(s + i, "&amp;", 5) == 0) c = '&';
            else if (len == 4 && memcmp(s + i, "&lt;", 4) == 0) c = '<';
            else if (len == 4 && memcmp(s + i, "&gt;", 4) == 0) c = '>';
            else if (len == 6 && memcmp(s + i, "&quot;", 6) == 0) c = '"';
            else if (len == 6 && memcmp(s + i, "&apos;", 6) == 0) c = '\'';
            else if (len > 3 && s[i + 1] == '#') {
                int j = i + 2, hex = s[j] == 'x' || s[j] == 'X';
                if (hex) j++;
                for (; j < i + len - 1; j++) {
                    char d = s[j];
                    int v = d >= '0' && d <= '9' ? d - '0' : hex && d >= 'a' && d <= 'f' ? d - 'a' + 10 : hex && d >= 'A' && d <= 'F' ? d - 'A' + 10 : -1;
                    if (v < 0) { ok = 0; break; }
                    c = c * (hex ? 16 : 10) + v;
                }
            } else ok = 0;
            if (ok && len) {
                /* encode as UTF-8 */
                if (c < 0x80) out[o++] = (char)c;
                else if (c < 0x800 && o < max - 2) { out[o++] = (char)(0xC0 | c >> 6); out[o++] = (char)(0x80 | (c & 63)); }
                else if (c < 0x10000 && o < max - 3) { out[o++] = (char)(0xE0 | c >> 12); out[o++] = (char)(0x80 | (c >> 6 & 63)); out[o++] = (char)(0x80 | (c & 63)); }
                i += len;
                continue;
            }
        }
        out[o++] = s[i++];
    }
    out[o] = 0;
    return o;
}

int am_xml_attr(const am_xml_tok *t, const char *name, char *out, int max)
{
    const char *p = t->attrs, *end = t->attrs + t->attrs_len;
    size_t nl = strlen(name);
    while (p < end) {
        const char *a, *v;
        char quote;
        while (p < end && !name_char(*p)) p++;
        a = p;
        while (p < end && name_char(*p)) p++;
        {
            size_t al = (size_t)(p - a);
            while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
            if (p >= end || *p != '=') continue;
            p++;
            while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
            if (p >= end || (*p != '"' && *p != '\'')) return -1;
            quote = *p++;
            v = p;
            while (p < end && *p != quote) p++;
            if (p >= end) return -1;
            if (al == nl && memcmp(a, name, nl) == 0) return am_xml_unescape(v, (int)(p - v), out, max);
            p++;
        }
    }
    return -1;
}

int am_xml_local_is(const am_xml_tok *t, const char *local)
{
    const char *n = t->name, *c = memchr(n, ':', t->name_len);
    int len = t->name_len;
    if (c) { len -= (int)(c + 1 - n); n = c + 1; }
    return (size_t)len == strlen(local) && memcmp(n, local, len) == 0;
}
