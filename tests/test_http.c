#include "t.h"
#include "core/http.h"
#include "core/version.h"

void test_http_request_etag(void)
{
    char buf[512];
    int n = am_http_request(buf, sizeof buf, "tile.openstreetmap.org", "/12/2287/1348.png", "\"abc\"");
    T_ASSERT(n > 0 && n == (int)strlen(buf));
    T_ASSERT(strncmp(buf, "GET /12/2287/1348.png HTTP/1.1\r\n", 32) == 0);
    T_ASSERT(strstr(buf, "\r\nHost: tile.openstreetmap.org\r\n") != NULL);
    T_ASSERT(strstr(buf, "\r\nUser-Agent: " AM_USER_AGENT "\r\n") != NULL);
    T_ASSERT(strstr(buf, "\r\nConnection: keep-alive\r\n") != NULL);
    T_ASSERT(strstr(buf, "\r\nIf-None-Match: \"abc\"\r\n") != NULL);
    T_ASSERT(strcmp(buf + n - 4, "\r\n\r\n") == 0);
    n = am_http_request(buf, sizeof buf, "h", "/p", "");
    T_ASSERT(strstr(buf, "If-None-Match") == NULL);
}

void test_http_request_small_buf(void)
{
    char buf[40];
    T_EQ_INT(am_http_request(buf, sizeof buf, "tile.openstreetmap.org", "/1/1/1.png", ""), -1);
}

void test_http_200(void)
{
    static const char r[] = "HTTP/1.1 200 OK\r\nContent-Type: image/png\r\ncontent-length: 1234\r\nETag: \"deadbeef\"\r\n\r\nPNGDATA";
    am_http_resp h;
    int n = am_http_parse_head(r, sizeof r - 1, &h);
    T_EQ_INT(n, (int)(strstr(r, "PNGDATA") - r));
    T_EQ_INT(h.status, 200);
    T_EQ_INT(h.content_length, 1234);
    T_EQ_INT(h.chunked, 0);
    T_EQ_INT(h.keep_alive, 1);
    T_ASSERT(strcmp(h.etag, "\"deadbeef\"") == 0);
}

void test_http_304(void)
{
    static const char r[] = "HTTP/1.1 304 Not Modified\r\nETag: \"x\"\r\n\r\n";
    am_http_resp h;
    T_ASSERT(am_http_parse_head(r, sizeof r - 1, &h) > 0);
    T_EQ_INT(h.status, 304);
    T_EQ_INT(h.content_length, 0);
}

void test_http_429_retry_after(void)
{
    static const char r[] = "HTTP/1.1 429 Too Many Requests\r\nRetry-After: 120\r\nContent-Length: 0\r\n\r\n";
    am_http_resp h;
    T_ASSERT(am_http_parse_head(r, sizeof r - 1, &h) > 0);
    T_EQ_INT(h.status, 429);
    T_EQ_INT(h.retry_after, 120);
}

void test_http_incomplete(void)
{
    static const char r[] = "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n";
    am_http_resp h;
    T_EQ_INT(am_http_parse_head(r, sizeof r - 1, &h), 0);
}

void test_http_garbage(void)
{
    static const char r[] = "<html>oops</html>\r\n\r\n";
    am_http_resp h;
    T_EQ_INT(am_http_parse_head(r, sizeof r - 1, &h), -1);
}

void test_http_close(void)
{
    static const char r[] = "HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: 3\r\n\r\n";
    am_http_resp h;
    T_ASSERT(am_http_parse_head(r, sizeof r - 1, &h) > 0);
    T_EQ_INT(h.keep_alive, 0);
}

void test_http_chunked(void)
{
    static const char r[] = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n";
    uint8_t body[64];
    static const char raw[] = "3\r\nabc\r\n4;ext=1\r\ndefg\r\n2\r\nhi\r\n0\r\n\r\n";
    am_http_resp h;
    int done = 0;
    long n;
    T_ASSERT(am_http_parse_head(r, sizeof r - 1, &h) > 0);
    T_EQ_INT(h.chunked, 1);
    memcpy(body, raw, sizeof raw - 1);
    n = am_http_dechunk(body, sizeof raw - 1, &done);
    T_EQ_INT(n, 9);
    T_EQ_INT(done, 1);
    T_EQ_MEM(body, "abcdefghi", 9);
}

void test_http_chunked_partial(void)
{
    uint8_t body[64];
    static const char raw[] = "3\r\nabc\r\n4\r\nde";
    int done = 0;
    memcpy(body, raw, sizeof raw - 1);
    T_EQ_INT(am_http_dechunk(body, sizeof raw - 1, &done), -2);   /* incomplete: caller must read more */
    T_EQ_INT(done, 0);
}
