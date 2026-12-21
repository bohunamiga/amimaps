/* HTTP/1.1 request building and response parsing (no I/O). */
#ifndef AM_HTTP_H
#define AM_HTTP_H
#include <stdint.h>

typedef struct {
    int status;
    long content_length;    /* -1 when absent */
    int chunked;
    int keep_alive;
    char etag[64];
    long retry_after;       /* seconds, 0 when absent */
} am_http_resp;

int am_http_request(char *buf, int cap, const char *host, const char *path, const char *etag);
int am_http_parse_head(const char *buf, int len, am_http_resp *out); /* 0 incomplete, >0 header length, -1 malformed */
long am_http_dechunk(uint8_t *buf, long len, int *done);
    /* whole chunked body in buf: returns body length (compacted in place, *done=1),
       -2 when more data is needed (buf untouched), -1 when malformed */
#endif
