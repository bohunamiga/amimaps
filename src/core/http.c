#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "core/http.h"
#include "core/version.h"

int am_http_request(char *buf, int cap, const char *host, const char *path, const char *etag)
{
    int n = snprintf(buf, cap,
                     "GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: " AM_USER_AGENT "\r\n"
                     "Accept: image/png\r\nConnection: keep-alive\r\n%s%s%s\r\n",
                     path, host, etag[0] ? "If-None-Match: " : "", etag, etag[0] ? "\r\n" : "");
    return (n < 0 || n >= cap) ? -1 : n;
}

/* Case-insensitive compare of a header name at p (length len) with name. */
static int is_hdr(const char *p, int len, const char *name)
{
    int i, n = (int)strlen(name);
    if (len < n + 1 || p[n] != ':') return 0;
    for (i = 0; i < n; i++)
        if (tolower((unsigned char)p[i]) != name[i]) return 0;
    return 1;
}

static const char *hdr_value(const char *p, const char *end)
{
    while (p < end && *p != ':') p++;
    p++;
    while (p < end && (*p == ' ' || *p == '\t')) p++;
    return p;
}

static int contains_ci(const char *p, const char *end, const char *word)
{
    int n = (int)strlen(word), i;
    for (; p + n <= end; p++) {
        for (i = 0; i < n && tolower((unsigned char)p[i]) == word[i]; i++) ;
        if (i == n) return 1;
    }
    return 0;
}

int am_http_parse_head(const char *buf, int len, am_http_resp *out)
{
    const char *end = NULL, *p, *line;
    int i, minor;
    for (i = 0; i + 3 < len; i++)
        if (buf[i] == '\r' && buf[i + 1] == '\n' && buf[i + 2] == '\r' && buf[i + 3] == '\n') { end = buf + i + 2; break; }
    if (len >= 5 && memcmp(buf, "HTTP/", 5) != 0) return -1;
    if (!end) return 0;
    memset(out, 0, sizeof *out);
    out->content_length = -1;
    if (sscanf(buf, "HTTP/1.%d %d", &minor, &out->status) != 2) return -1;
    out->keep_alive = minor >= 1;
    for (p = buf; p < end && *p != '\n'; p++) ;
    for (line = p + 1; line < end; line = p + 1) {
        const char *v;
        for (p = line; p < end && *p != '\r'; p++) ;
        v = hdr_value(line, p);
        if (is_hdr(line, (int)(p - line), "content-length")) out->content_length = strtol(v, NULL, 10);
        else if (is_hdr(line, (int)(p - line), "transfer-encoding")) out->chunked = contains_ci(v, p, "chunked");
        else if (is_hdr(line, (int)(p - line), "connection")) out->keep_alive = !contains_ci(v, p, "close");
        else if (is_hdr(line, (int)(p - line), "retry-after")) out->retry_after = strtol(v, NULL, 10);
        else if (is_hdr(line, (int)(p - line), "etag")) {
            int n = (int)(p - v) < 63 ? (int)(p - v) : 63;
            memcpy(out->etag, v, n);
            out->etag[n] = 0;
        }
        p++;   /* '\n' */
    }
    if (out->status == 304 || out->status == 204) out->content_length = 0;
    return (int)(end - buf) + 2;
}

long am_http_dechunk(uint8_t *buf, long len, int *done)
{
    long pos = 0, out = 0, pass;
    *done = 0;
    for (pass = 0; pass < 2; pass++) {        /* pass 0 checks completeness, pass 1 compacts */
        pos = 0; out = 0;
        for (;;) {
            long size = 0;
            int digits = 0;
            while (pos < len && isxdigit(buf[pos])) {
                int c = buf[pos++];
                size = size * 16 + (isdigit(c) ? c - '0' : (tolower(c) - 'a' + 10));
                digits++;
            }
            if (pos >= len) return -2;
            if (!digits || size < 0) return -1;
            while (pos < len && buf[pos] != '\n') pos++;   /* skip extensions and CR */
            if (pos >= len) return -2;
            pos++;
            if (size == 0) {
                if (pos + 2 > len) return -2;          /* final CRLF (no trailers supported) */
                break;
            }
            if (pos + size + 2 > len) return -2;
            if (pass == 1) memmove(buf + out, buf + pos, size);
            out += size;
            pos += size + 2;
        }
    }
    *done = 1;
    return out;
}
