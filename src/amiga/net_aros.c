/* HTTPS client for AROS aarch64: bsdsocket.library + mbedTLS, keep-alive connection. */
#include <exec/types.h>
#include <proto/exec.h>
#include <proto/bsdsocket.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <netdb.h>
#include <utility/tagitem.h>
#include <dos/dos.h>

#include "amiga/net.h"
#include "core/platform.h"

#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/x509_crt.h>
#include <stdio.h>

#define BUF_SIZE   (256 * 1024)
#define IO_TIMEOUT 20   /* seconds without progress before a connection is dropped */
#define DOWN_MS    30000
#define CA_MAX     (512 * 1024)

static const char *const ca_paths[] = {
    "SYS:Certificates/ca-bundle.crt",
    "PROGDIR:ca-bundle.crt",
    "DEVS:Certificates/ca-bundle.crt",
    NULL
};

struct Library *SocketBase;
static mbedtls_x509_crt ca_chain;
static int ca_loaded;

/* libmbedx509 in the AROS SDK is built without MBEDTLS_FS_IO, so read the
   system CA bundle ourselves and hand the PEM data to mbedtls_x509_crt_parse().
   PEM parsing requires a buffer that includes the terminating NUL byte. */
static int load_ca_bundle(void)
{
    FILE *f = NULL;
    unsigned char *buf;
    size_t n;
    int i, r;
    for (i = 0; ca_paths[i] && !f; i++) f = fopen(ca_paths[i], "rb");
    if (!f) {
        fprintf(stderr, "AmiMaps network: cannot open CA bundle (SYS:Certificates, PROGDIR, DEVS:Certificates)\n");
        return -1;
    }
    buf = malloc(CA_MAX);
    if (!buf) {
        fprintf(stderr, "AmiMaps network: cannot allocate CA bundle buffer\n");
        fclose(f);
        return -1;
    }
    n = fread(buf, 1, CA_MAX - 1, f);
    if (ferror(f)) {
        fprintf(stderr, "AmiMaps network: error reading CA bundle %s\n", ca_paths[i - 1]);
        fclose(f);
        free(buf);
        return -1;
    }
    fclose(f);
    if (n == 0) {
        fprintf(stderr, "AmiMaps network: CA bundle %s is empty\n", ca_paths[i - 1]);
        free(buf);
        return -1;
    }
    buf[n] = 0;
    mbedtls_x509_crt_init(&ca_chain);
    r = mbedtls_x509_crt_parse(&ca_chain, buf, n + 1);
    free(buf);
    if (r < 0) {
        fprintf(stderr, "AmiMaps network: cannot parse CA bundle %s (%lu bytes, mbedTLS error %d)\n",
                ca_paths[i - 1], (unsigned long)n, r);
        mbedtls_x509_crt_free(&ca_chain);
        return -1;
    }
    ca_loaded = 1;
    return 0;
}

struct am_conn {
    char host[64];
    long sock;
    uint8_t *buf;
    struct in_addr addr;
    int have_addr;
    uint32_t down_until;
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config conf;
    mbedtls_ctr_drbg_context drbg;
    mbedtls_entropy_context entropy;
    int tls_up;
};

int am_net_init(void)
{
    if (SocketBase) return 0;
    SocketBase = OpenLibrary((CONST_STRPTR)"bsdsocket.library", 4);
    if (!SocketBase) {
        fprintf(stderr, "AmiMaps network: cannot open bsdsocket.library version 4\n");
        return -1;
    }
    if (!ca_loaded) {
        if (load_ca_bundle() != 0) {
            CloseLibrary(SocketBase);
            SocketBase = NULL;
            return -1;
        }
        ca_loaded = 1;
    }
    return 0;
}

void am_net_cleanup(void)
{
    if (SocketBase) CloseLibrary(SocketBase);
    SocketBase = NULL;
}

static void drop(am_conn *c)
{
    if (c->tls_up) { mbedtls_ssl_close_notify(&c->ssl); c->tls_up = 0; }
    if (c->sock >= 0) { CloseSocket(c->sock); c->sock = -1; }
}

/* Waits for socket readiness; SIGBREAKF_CTRL_C aborts the wait immediately. */
static int sock_wait(am_conn *c, int for_read, int for_write)
{
    fd_set fds;
    struct timeval tv;
    ULONG sigs;
    int e;
    FD_ZERO(&fds);
    FD_SET(c->sock, &fds);
    tv.tv_secs = IO_TIMEOUT;
    tv.tv_micro = 0;
    sigs = SIGBREAKF_CTRL_C;
    e = WaitSelect(c->sock + 1, for_read ? &fds : NULL, for_write ? &fds : NULL,
                   NULL, &tv, &sigs);
    return e > 0 ? 0 : -1;
}

static int bio_send(void *ctx, const unsigned char *buf, size_t len)
{
    am_conn *c = ctx;
    for (;;) {
        int r = send(c->sock, (const char *)buf, (int)len, 0);
        if (r >= 0) return r;
        int e = Errno();
        if (e == EINPROGRESS || e == EWOULDBLOCK || e == EAGAIN) {
            if (sock_wait(c, 0, 1) < 0) return MBEDTLS_ERR_NET_SEND_FAILED;
            continue;
        }
        return MBEDTLS_ERR_NET_SEND_FAILED;
    }
}

static int bio_recv(void *ctx, unsigned char *buf, size_t len)
{
    am_conn *c = ctx;
    for (;;) {
        int r = recv(c->sock, (char *)buf, (int)len, 0);
        if (r >= 0) return r;
        int e = Errno();
        if (e == EINPROGRESS || e == EWOULDBLOCK || e == EAGAIN) {
            if (sock_wait(c, 1, 0) < 0) return MBEDTLS_ERR_NET_RECV_FAILED;
            continue;
        }
        return MBEDTLS_ERR_NET_RECV_FAILED;
    }
}

/* Non-blocking connect: waits with WaitSelect(), so it has the same timeout as the transfers
   and am_fetch_stop() (CTRL_C) breaks it at once. */
static int tcp_connect(am_conn *c)
{
    struct sockaddr_in sa;
    long on = 1;
    int err = 0;
    socklen_t errlen = sizeof err;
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
    if (getsockopt(c->sock, SOL_SOCKET, SO_ERROR, (char *)&err, &errlen) < 0 || err) return -1;
    (void)on;
    return 0;
}

static int connect_tls(am_conn *c)
{
    int r;
    /* down_until == 0: never failed. am_ms() counts from 1978 and wraps, so 0 is not "long ago". */
    if (c->down_until && (int32_t)(am_ms() - c->down_until) < 0) return -1;
    c->down_until = 0;
    if (!c->have_addr) {
        struct hostent *he = gethostbyname(c->host);
        if (!he) { c->down_until = (am_ms() + DOWN_MS) | 1; return -1; }
        memcpy(&c->addr, he->h_addr, sizeof c->addr);
        c->have_addr = 1;
    }
    if (tcp_connect(c) != 0) { drop(c); c->down_until = (am_ms() + DOWN_MS) | 1; return -1; }

    mbedtls_entropy_init(&c->entropy);
    mbedtls_ctr_drbg_init(&c->drbg);
    mbedtls_ssl_config_init(&c->conf);
    mbedtls_ssl_init(&c->ssl);

    if (mbedtls_ctr_drbg_seed(&c->drbg, mbedtls_entropy_func, &c->entropy, NULL, 0) != 0 ||
        mbedtls_ssl_config_defaults(&c->conf, MBEDTLS_SSL_IS_CLIENT,
                                    MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT) != 0) {
        drop(c);
        return -1;
    }
    mbedtls_ssl_conf_authmode(&c->conf, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&c->conf, &ca_chain, NULL);
    mbedtls_ssl_conf_rng(&c->conf, mbedtls_ctr_drbg_random, &c->drbg);
    if (mbedtls_ssl_setup(&c->ssl, &c->conf) != 0 ||
        mbedtls_ssl_set_hostname(&c->ssl, c->host) != 0) {
        drop(c);
        return -1;
    }
    mbedtls_ssl_set_bio(&c->ssl, c, bio_send, bio_recv, NULL);

    for (;;) {
        r = mbedtls_ssl_handshake(&c->ssl);
        if (r == 0) break;
        if (r != MBEDTLS_ERR_SSL_WANT_READ && r != MBEDTLS_ERR_SSL_WANT_WRITE) { drop(c); return -1; }
        if (sock_wait(c, r == MBEDTLS_ERR_SSL_WANT_READ, r == MBEDTLS_ERR_SSL_WANT_WRITE) < 0) {
            drop(c);
            return -1;
        }
    }
    c->tls_up = 1;
    return 0;
}

am_conn *am_conn_open(const char *host)
{
    am_conn *c = calloc(1, sizeof *c);
    if (!c) {
        fprintf(stderr, "AmiMaps network: cannot allocate connection\n");
        return NULL;
    }
    strncpy(c->host, host, sizeof c->host - 1);
    c->sock = -1;
    c->buf = malloc(BUF_SIZE);
    if (!c->buf) {
        fprintf(stderr, "AmiMaps network: cannot allocate connection buffer\n");
        am_conn_close(c);
        return NULL;
    }
    return c;
}

/* One request on the current connection. Returns 0 ok, -1 error, -2 error before any reply byte. */
static int request(am_conn *c, const char *path, const char *etag, am_http_resp *resp, uint8_t **body, long *len)
{
    char req[512];
    long got = 0, hlen = 0;
    int n = am_http_request(req, sizeof req, c->host, path, etag ? etag : "");
    if (n < 0 || mbedtls_ssl_write(&c->ssl, (const unsigned char *)req, (size_t)n) != n) return -2;
    for (;;) {
        int r;
        if (got >= BUF_SIZE) return -1;
        r = mbedtls_ssl_read(&c->ssl, c->buf + got, (size_t)(BUF_SIZE - got));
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
        int reused = c->tls_up;
        if (!c->tls_up && connect_tls(c) != 0) return -1;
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
    mbedtls_ssl_free(&c->ssl);
    mbedtls_ssl_config_free(&c->conf);
    mbedtls_ctr_drbg_free(&c->drbg);
    mbedtls_entropy_free(&c->entropy);
    free(c->buf);
    free(c);
}
