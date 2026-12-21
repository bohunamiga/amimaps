/* HTTPS client for one process: bsdsocket.library + AmiSSL v5, keep-alive connection. */
#ifndef AM_NET_H
#define AM_NET_H
#include <stdint.h>
#include "core/http.h"

int  am_net_init(void);    /* opens bsdsocket.library and AmiSSL; only ONE process may use this module; 0 ok */
void am_net_cleanup(void);

typedef struct am_conn am_conn;
am_conn *am_conn_open(const char *host);
int  am_conn_get(am_conn *c, const char *path, const char *etag, am_http_resp *resp, uint8_t **body, long *len);
     /* 0 ok (status in resp), -1 network or protocol error; body valid until the next call */
void am_conn_close(am_conn *c);
#endif
