/* Only one process uses the network (the fetcher, or FetchTest's main process), so the library
   bases are plain globals opened and closed by that process. */
#include <exec/types.h>
#include <dos/dos.h>
#include <exec/execbase.h>
#include <proto/exec.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

struct Library *SocketBase, *AmiSSLMasterBase, *AmiSSLBase, *AmiSSLExtBase;

#include <proto/bsdsocket.h>
#include <proto/amisslmaster.h>
#include <proto/amissl.h>
#include <libraries/amisslmaster.h>
#include <amissl/amissl.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <netdb.h>
#include <utility/tagitem.h>
#include "amiga/net.h"
#include "core/platform.h"

#define BUF_SIZE (256 * 1024)
#define DOWN_MS 30000   /* after a failed connect, no new attempt for this long: tiles come from disk */

struct am_conn {
    char host[64];
    long sock;
    SSL_CTX *ctx;
    SSL *ssl;
    uint8_t *buf;
    struct in_addr addr;   /* resolved once: a dead DNS server would block every tile */
    int have_addr;
    uint32_t down_until;   /* am_ms() time before which connecting is not tried again */
};

int am_net_init(void)
{
    SocketBase = OpenLibrary((CONST_STRPTR)"bsdsocket.library", 4);
    if (!SocketBase) goto fail;
    AmiSSLMasterBase = OpenLibrary((CONST_STRPTR)"amisslmaster.library", AMISSLMASTER_MIN_VERSION);
    if (!AmiSSLMasterBase) goto fail;
    if (OpenAmiSSLTags(AMISSL_CURRENT_VERSION,
                       AmiSSL_UsesOpenSSLStructs, FALSE,
                       AmiSSL_GetAmiSSLBase, (ULONG)&AmiSSLBase,
                       AmiSSL_GetAmiSSLExtBase, (ULONG)&AmiSSLExtBase,
                       AmiSSL_SocketBase, (ULONG)SocketBase,
                       TAG_DONE) != 0) goto fail;
    return 0;
fail:
    am_net_cleanup();
    return -1;
}

void am_net_cleanup(void)
{
    if (AmiSSLBase) CloseAmiSSL();
    AmiSSLBase = AmiSSLExtBase = NULL;
    if (AmiSSLMasterBase) CloseLibrary(AmiSSLMasterBase);
    AmiSSLMasterBase = NULL;
    if (SocketBase) CloseLibrary(SocketBase);
    SocketBase = NULL;
}

static void drop(am_conn *c)
{
    if (c->ssl) { SSL_free(c->ssl); c->ssl = NULL; }
    if (c->sock >= 0) { CloseSocket(c->sock); c->sock = -1; }
}

#define IO_TIMEOUT 20   /* seconds without progress before a connection is dropped */

/* The socket is non-blocking: blocking reads on WinUAE's emulated bsdsocket.library sometimes
   never return. Every SSL call goes through here and waits with WaitSelect(), which also gives
   the timeout. Returns the SSL call's result, or -1 on error or timeout. */
static int ssl_wait(am_conn *c, int r)
{
    fd_set fds;
    struct timeval tv;
    ULONG sigs;
    int e = SSL_get_error(c->ssl, r);
    if (e != SSL_ERROR_WANT_READ && e != SSL_ERROR_WANT_WRITE) return -1;
    FD_ZERO(&fds);
    FD_SET(c->sock, &fds);
    tv.tv_secs = IO_TIMEOUT;
    tv.tv_micro = 0;
    sigs = SIGBREAKF_CTRL_C;   /* am_fetch_stop() breaks a wait at once */
    if (WaitSelect(c->sock + 1, e == SSL_ERROR_WANT_READ ? &fds : NULL, e == SSL_ERROR_WANT_WRITE ? &fds : NULL,
                   NULL, &tv, &sigs) <= 0) return -1;
    return 0;
}

static int ssl_connect(am_conn *c)
{
    int r;
    while ((r = SSL_connect(c->ssl)) != 1)
        if (ssl_wait(c, r) < 0) return -1;
    return 0;
}

static int ssl_write(am_conn *c, const void *p, int n)
{
    int r;
    while ((r = SSL_write(c->ssl, p, n)) <= 0)
        if (ssl_wait(c, r) < 0) return -1;
    return r;
}

/* > 0 bytes, 0 orderly close, -1 error or timeout */
static int ssl_read(am_conn *c, void *p, int n)
{
    int r;
    while ((r = SSL_read(c->ssl, p, n)) <= 0) {
        if (SSL_get_error(c->ssl, r) == SSL_ERROR_ZERO_RETURN) return 0;
        if (ssl_wait(c, r) < 0) return -1;
    }
    return r;
}

/* Non-blocking connect: waits with WaitSelect(), so it has the same timeout as the transfers
   and am_fetch_stop() (CTRL_C) breaks it at once. */
static int tcp_connect(am_conn *c)
{
    struct sockaddr_in sa;
    long on = 1, err = 0, errlen = sizeof err;
    fd_set fds;
    struct timeval tv;
    ULONG sigs = SIGBREAKF_CTRL_C;
    c->sock = socket(AF_INET, SOCK_STREAM, 0);
    if (c->sock < 0) return -1;
    IoctlSocket(c->sock, FIONBIO, (char *)&on);
    memset(&sa, 0, sizeof sa);
    sa.sin_family = AF_INET;
    sa.sin_port = htons(443);
    sa.sin_addr = c->addr;
    if (connect(c->sock, (struct sockaddr *)&sa, sizeof sa) == 0) return 0;
    if (Errno() != EINPROGRESS) return -1;
    FD_ZERO(&fds);
    FD_SET(c->sock, &fds);
    tv.tv_secs = IO_TIMEOUT;
    tv.tv_micro = 0;
    if (WaitSelect(c->sock + 1, NULL, &fds, NULL, &tv, &sigs) <= 0) return -1;
    if (getsockopt(c->sock, SOL_SOCKET, SO_ERROR, &err, &errlen) < 0 || err) return -1;
    return 0;
}

static int connect_tls(am_conn *c)
{
    /* down_until == 0: never failed. am_ms() counts from 1978 and wraps, so 0 is not "long ago". */
    if (c->down_until && (int32_t)(am_ms() - c->down_until) < 0) return -1;   /* network was down a moment ago */
    c->down_until = 0;
    if (!c->have_addr) {
        struct hostent *he = gethostbyname((STRPTR)c->host);
        if (!he) { c->down_until = (am_ms() + DOWN_MS) | 1; return -1; }
        memcpy(&c->addr, he->h_addr, sizeof c->addr);
        c->have_addr = 1;
    }
    if (tcp_connect(c) != 0) { drop(c); c->down_until = (am_ms() + DOWN_MS) | 1; return -1; }
    c->ssl = SSL_new(c->ctx);
    if (!c->ssl) { drop(c); return -1; }
    SSL_set_fd(c->ssl, c->sock);
    SSL_set_tlsext_host_name(c->ssl, c->host);
    SSL_set1_host(c->ssl, c->host);
    if (ssl_connect(c) != 0) { drop(c); return -1; }
    return 0;
}

am_conn *am_conn_open(const char *host)
{
    am_conn *c = calloc(1, sizeof *c);
    if (!c) return NULL;
    strncpy(c->host, host, sizeof c->host - 1);
    c->sock = -1;
    c->buf = malloc(BUF_SIZE);
    c->ctx = SSL_CTX_new(TLS_client_method());
    if (!c->buf || !c->ctx) { am_conn_close(c); return NULL; }
    SSL_CTX_set_default_verify_paths(c->ctx);
    SSL_CTX_set_verify(c->ctx, SSL_VERIFY_PEER, NULL);
    return c;
}

/* One request on the current connection. Returns 0 ok, -1 error, -2 error before any reply byte. */
static int request(am_conn *c, const char *path, const char *etag, am_http_resp *resp, uint8_t **body, long *len)
{
    char req[512];
    long got = 0, hlen = 0;
    int n = am_http_request(req, sizeof req, c->host, path, etag ? etag : "");
    if (n < 0 || ssl_write(c, req, n) != n) return -2;
    for (;;) {
        int r;
        if (got >= BUF_SIZE) return -1;
        r = ssl_read(c, c->buf + got, BUF_SIZE - got);
        if (r <= 0) {
            if (got == 0) return -2;
            if (hlen > 0 && resp->content_length < 0 && !resp->chunked) break;   /* body ends at close */
            return -1;
        }
        got += r;
        if (hlen == 0) {
            hlen = am_http_parse_head((const char *)c->buf, (int)got, resp);
            if (hlen < 0) return -1;
            if (hlen == 0) continue;
        }
        if (resp->chunked) {
            int done;
            long bl = am_http_dechunk(c->buf + hlen, got - hlen, &done);
            if (bl == -1) return -1;
            if (bl >= 0) { *body = c->buf + hlen; *len = bl; return 0; }
        } else if (resp->content_length >= 0 && got - hlen >= resp->content_length) {
            *body = c->buf + hlen;
            *len = resp->content_length;
            return 0;
        }
    }
    *body = c->buf + hlen;
    *len = got - hlen;
    resp->keep_alive = 0;
    return 0;
}

int am_conn_get(am_conn *c, const char *path, const char *etag, am_http_resp *resp, uint8_t **body, long *len)
{
    int attempt, rc = -1;
    for (attempt = 0; attempt < 2; attempt++) {
        int reused = c->ssl != NULL;
        if (!c->ssl && connect_tls(c) != 0) return -1;
        rc = request(c, path, etag, resp, body, len);
        if (rc == 0) {
            if (!resp->keep_alive) drop(c);
            return 0;
        }
        drop(c);
        if (!(rc == -2 && reused)) break;   /* retry once: the server closed an idle keep-alive connection */
    }
    return -1;
}

void am_conn_close(am_conn *c)
{
    if (!c) return;
    drop(c);
    if (c->ctx) SSL_CTX_free(c->ctx);
    free(c->buf);
    free(c);
}
