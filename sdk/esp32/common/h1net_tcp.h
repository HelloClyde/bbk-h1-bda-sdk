/* SPDX-License-Identifier: Apache-2.0
 * H1 ESP32 contributors. SDK import with copyright-holder authorization. */
#ifndef H1NET_TCP_H
#define H1NET_TCP_H
#include "h1net_client.h"
enum {H1NET_TCP_CONNECTING=1,H1NET_TCP_CONNECTED=2,H1NET_TCP_EOF=3,H1NET_TCP_FAILED=4,H1NET_TCP_CLOSED=5};
typedef struct {
    uint32_t id,state,error,received,delivered,rx_buffered,accepted,sent,tx_buffered;
} h1net_tcp_info;
int h1net_tcp_open(h1net_client *,const char *host,unsigned port,uint32_t timeout,uint32_t *id);
int h1net_tcp_get_info(h1net_client *,uint32_t id,h1net_tcp_info *);
/* Busy is a normal result, exposed as H1NET_REMOTE with remote_status=BUSY.
 * Never resend a timed-out/unknown RPC. Offsets advance only after an ACK. */
int h1net_tcp_write(h1net_client *,uint32_t id,uint32_t offset,const uint8_t *,unsigned size);
int h1net_tcp_read(h1net_client *,uint32_t id,uint32_t offset,uint8_t *,unsigned wanted,unsigned *received);
int h1net_tcp_close(h1net_client *,uint32_t id);
int h1net_tcp_valid_host(const uint8_t *,unsigned length);
#endif
