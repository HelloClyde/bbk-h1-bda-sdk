/* SPDX-License-Identifier: Apache-2.0
 * H1 ESP32 contributors. SDK import with copyright-holder authorization. */
#include "h1net_tcp.h"
static int available(h1net_client *c)
{int e;if(!c->ready&&(e=h1net_hello(c)))return e;if(!(c->features&H1NET_CAP_TCP_STREAM)){if((e=h1net_capabilities(c)))return e;}return c->features&H1NET_CAP_TCP_STREAM?0:H1NET_PROTOCOL;}
int h1net_tcp_open(h1net_client *c,const char *host,unsigned port,uint32_t timeout,uint32_t *id)
{
    uint8_t p[261],r[4];unsigned n=0,used=0;int e;if(id)*id=0;
    if(!host||!id||!port||port>65535||timeout<1000||timeout>60000)return H1NET_PROTOCOL;
    while(n<=253&&host[n])++n;if(!h1net_tcp_valid_host((const uint8_t *)host,n))return H1NET_PROTOCOL;
    if((e=available(c)))return e;h1net_put32(p,port);h1net_put32(p+4,timeout);for(unsigned i=0;i<n;++i)p[8+i]=(uint8_t)host[i];
    e=h1net_rpc(c,H1NET_TCP_OPEN,p,n+8,r,sizeof r,&used);if(e)return e;if(used!=4||!h1net_u32(r))return H1NET_PROTOCOL;*id=h1net_u32(r);return 0;
}
int h1net_tcp_get_info(h1net_client *c,uint32_t id,h1net_tcp_info *info)
{
    uint8_t p[4],r[36];unsigned n=0;if(!id||!info)return H1NET_PROTOCOL;h1net_put32(p,id);
    int e=h1net_rpc(c,H1NET_TCP_INFO,p,4,r,sizeof r,&n);if(e)return e;if(n!=36)return H1NET_PROTOCOL;
    uint32_t *w=(uint32_t *)(void *)info;for(unsigned i=0;i<9;++i)w[i]=h1net_u32(r+4*i);
    if(info->id!=id||info->state<1||info->state>5||info->received<info->delivered||info->rx_buffered!=info->received-info->delivered||info->accepted<info->sent||info->tx_buffered!=info->accepted-info->sent)return H1NET_PROTOCOL;return 0;
}
int h1net_tcp_write(h1net_client *c,uint32_t id,uint32_t offset,const uint8_t *data,unsigned size)
{
    uint8_t p[512],r[8];unsigned n=0;if(!id||!data||!size||size>504||size>UINT32_MAX-offset)return H1NET_PROTOCOL;
    h1net_put32(p,id);h1net_put32(p+4,offset);for(unsigned i=0;i<size;++i)p[i+8]=data[i];
    int e=h1net_rpc(c,H1NET_TCP_WRITE,p,size+8,r,sizeof r,&n);if(e)return e;return n==8&&h1net_u32(r)==id&&h1net_u32(r+4)==offset+size?0:H1NET_PROTOCOL;
}
int h1net_tcp_read(h1net_client *c,uint32_t id,uint32_t offset,uint8_t *data,unsigned wanted,unsigned *received)
{
    uint8_t p[12],r[512];unsigned n=0;if(received)*received=0;if(!id||!data||!received||!wanted||wanted>500)return H1NET_PROTOCOL;
    h1net_put32(p,id);h1net_put32(p+4,offset);h1net_put32(p+8,wanted);int e=h1net_rpc(c,H1NET_TCP_READ,p,12,r,sizeof r,&n);if(e)return e;
    if(n<12||h1net_u32(r)!=id||h1net_u32(r+4)!=offset||h1net_u32(r+8)!=n-12||n-12>wanted)return H1NET_PROTOCOL;
    *received=n-12;for(unsigned i=0;i<n-12;++i)data[i]=r[12+i];return 0;
}
int h1net_tcp_close(h1net_client *c,uint32_t id)
{uint8_t p[4];unsigned n=0;if(!id)return H1NET_PROTOCOL;h1net_put32(p,id);int e=h1net_rpc(c,H1NET_TCP_CLOSE,p,4,0,0,&n);return e?e:n?H1NET_PROTOCOL:0;}
