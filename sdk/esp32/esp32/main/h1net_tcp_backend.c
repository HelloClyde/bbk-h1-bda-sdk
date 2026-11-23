/* SPDX-License-Identifier: Apache-2.0
 * H1 ESP32 contributors. SDK import with copyright-holder authorization. */
/* Generic TCP byte transport. QQ protocol and keys remain on H1. */
#include "h1net_platform.h"
#include "h1net_tcp.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#define TCP_SLOTS 2u
#define TCP_RING 8192u
typedef struct {
    h1net_tcp_info info;
    char host[254];unsigned port,timeout;
    uint8_t rx[TCP_RING],tx[TCP_RING];unsigned rx_head,tx_head;
    bool worker,cancel,retired;
} tcp_slot;
static tcp_slot slots[TCP_SLOTS];static SemaphoreHandle_t lock;static uint32_t next_id;
static void take(void){xSemaphoreTake(lock,portMAX_DELAY);}
static void give(void){xSemaphoreGive(lock);}
static void wipe(tcp_slot *s){h1net_secure_clear(s,sizeof *s);}
static tcp_slot *find(uint32_t id){for(unsigned i=0;i<TCP_SLOTS;++i)if(slots[i].info.id==id&&!slots[i].retired)return &slots[i];return NULL;}
static void ring_in(uint8_t *ring,unsigned head,unsigned used,const uint8_t *p,unsigned n)
{for(unsigned i=0;i<n;++i)ring[(head+used+i)%TCP_RING]=p[i];}
static void ring_out(const uint8_t *ring,unsigned head,uint8_t *p,unsigned n)
{for(unsigned i=0;i<n;++i)p[i]=ring[(head+i)%TCP_RING];}
static void worker(void *arg)
{
    tcp_slot *s=arg;int fd=-1;struct addrinfo hints={.ai_family=AF_INET,.ai_socktype=SOCK_STREAM},*addresses=NULL;
    char port[6];snprintf(port,sizeof port,"%u",s->port);uint32_t failure=H1NET_ERROR_NETWORK,state=H1NET_TCP_FAILED;
    int64_t deadline=esp_timer_get_time()+(int64_t)s->timeout*1000;
    if(getaddrinfo(s->host,port,&hints,&addresses))goto done;
    for(struct addrinfo *a=addresses;a;a=a->ai_next){
        fd=socket(a->ai_family,a->ai_socktype,a->ai_protocol);if(fd<0)continue;
        if(fcntl(fd,F_SETFL,fcntl(fd,F_GETFL,0)|O_NONBLOCK)<0){close(fd);fd=-1;continue;}
        int e=connect(fd,a->ai_addr,a->ai_addrlen);if(e==0)break;
        if(errno!=EINPROGRESS){close(fd);fd=-1;continue;}
        for(;;){
            take();bool cancel=s->cancel;give();if(cancel||!h1net_wifi_connected())goto done;
            if(esp_timer_get_time()>deadline){failure=H1NET_ERROR_TIMEOUT;goto done;}
            fd_set writable;FD_ZERO(&writable);FD_SET(fd,&writable);struct timeval tv={0,100000};
            int n=select(fd+1,NULL,&writable,NULL,&tv);if(n<0&&errno==EINTR)continue;if(n<0)goto done;if(!n)continue;
            int error=0;socklen_t size=sizeof error;if(getsockopt(fd,SOL_SOCKET,SO_ERROR,&error,&size)<0||error){close(fd);fd=-1;}break;
        }
        if(fd>=0)break;
    }
    if(fd<0)goto done;
    freeaddrinfo(addresses);addresses=NULL;
    take();s->info.state=H1NET_TCP_CONNECTED;give();
    for(;;){
        uint8_t buffer[1024];take();bool cancel=s->cancel;unsigned tx=s->info.tx_buffered,room=TCP_RING-s->info.rx_buffered;
        unsigned send_size=tx<sizeof buffer?tx:sizeof buffer;if(send_size)ring_out(s->tx,s->tx_head,buffer,send_size);give();
        if(cancel){state=H1NET_TCP_CLOSED;failure=H1NET_ERROR_CANCELLED;break;}
        if(!h1net_wifi_connected()){failure=H1NET_ERROR_WIFI;break;}
        fd_set reads,writes;FD_ZERO(&reads);FD_ZERO(&writes);if(room)FD_SET(fd,&reads);if(tx)FD_SET(fd,&writes);
        struct timeval tv={0,100000};int selected=select(fd+1,&reads,&writes,NULL,&tv);
        if(selected<0){if(errno==EINTR)continue;break;}
        if(tx&&FD_ISSET(fd,&writes)){
            int n=send(fd,buffer,send_size,0);
            if(n>0){take();s->tx_head=(s->tx_head+(unsigned)n)%TCP_RING;s->info.sent+=(unsigned)n;s->info.tx_buffered-=(unsigned)n;give();}
            else if(n<0&&errno!=EAGAIN&&errno!=EWOULDBLOCK&&errno!=EINTR)break;
        }
        if(room&&FD_ISSET(fd,&reads)){
            unsigned wanted=room<sizeof buffer?room:sizeof buffer;int n=recv(fd,buffer,wanted,0);
            if(n>0){take();if((unsigned)n>UINT32_MAX-s->info.received){give();failure=H1NET_ERROR_LIMIT;break;}ring_in(s->rx,s->rx_head,s->info.rx_buffered,buffer,(unsigned)n);s->info.received+=(unsigned)n;s->info.rx_buffered+=(unsigned)n;give();}
            else if(n==0){state=H1NET_TCP_EOF;failure=0;break;}
            else if(errno!=EAGAIN&&errno!=EWOULDBLOCK&&errno!=EINTR)break;
        }
    }
done:
    if(addresses)freeaddrinfo(addresses);
    if(fd>=0)close(fd);
    take();s->worker=false;s->info.state=state;s->info.error=failure;if(s->retired)wipe(s);give();vTaskDelete(NULL);
}
void h1net_tcp_init(void){lock=xSemaphoreCreateMutex();assert(lock);}
void h1net_tcp_disconnected(void)
{take();for(unsigned i=0;i<TCP_SLOTS;++i){tcp_slot *s=&slots[i];if(s->worker){s->cancel=s->retired=true;}else wipe(s);}give();}
uint16_t h1net_tcp_dispatch(void *unused,uint8_t op,const uint8_t *p,unsigned n,uint8_t *out,unsigned *used)
{
    (void)unused;*used=0;
    if(op==H1NET_TCP_OPEN){
        if(n<9||n>261||!h1net_tcp_valid_host(p+8,n-8))return H1NET_INVALID;
        unsigned port=h1net_u32(p),timeout=h1net_u32(p+4);if(!port||port>65535||timeout<1000||timeout>60000)return H1NET_INVALID;
        if(!h1net_wifi_connected())return H1NET_NOT_CONNECTED;
        take();tcp_slot *s=NULL;for(unsigned i=0;i<TCP_SLOTS;++i)if(!slots[i].info.id){s=&slots[i];break;}
        if(!s){give();return H1NET_BUSY;}wipe(s);if(!++next_id)++next_id;s->info.id=next_id;s->info.state=H1NET_TCP_CONNECTING;
        memcpy(s->host,p+8,n-8);s->host[n-8]=0;s->port=port;s->timeout=timeout;s->worker=true;
        if(xTaskCreate(worker,"h1_tcp",5120,s,4,NULL)!=pdPASS){wipe(s);give();return H1NET_INTERNAL;}
        h1net_put32(out,s->info.id);*used=4;give();return H1NET_OK;
    }
    if(n<4||!h1net_u32(p))return H1NET_INVALID;
    take();tcp_slot *s=find(h1net_u32(p));uint16_t status=H1NET_OK;
    if(!s){give();return H1NET_BAD_JOB;}
    if(op==H1NET_TCP_INFO&&n==4){uint32_t *w=(uint32_t *)(void *)&s->info;for(unsigned i=0;i<9;++i)h1net_put32(out+4*i,w[i]);*used=36;}
    else if(op==H1NET_TCP_CLOSE&&n==4){s->cancel=s->retired=true;if(!s->worker)wipe(s);}
    else if(op==H1NET_TCP_WRITE&&n>8&&n<=512){
        unsigned size=n-8;uint32_t offset=h1net_u32(p+4);
        if(offset!=s->info.accepted||size>UINT32_MAX-offset)status=H1NET_INVALID;
        else if(s->info.state==H1NET_TCP_CONNECTING||size>TCP_RING-s->info.tx_buffered)status=H1NET_BUSY;
        else if(s->info.state!=H1NET_TCP_CONNECTED)status=H1NET_NOT_CONNECTED;
        else {ring_in(s->tx,s->tx_head,s->info.tx_buffered,p+8,size);s->info.tx_buffered+=size;s->info.accepted+=size;h1net_put32(out,s->info.id);h1net_put32(out+4,s->info.accepted);*used=8;}
    }else if(op==H1NET_TCP_READ&&n==12){
        uint32_t offset=h1net_u32(p+4),wanted=h1net_u32(p+8);
        if(offset!=s->info.delivered||!wanted||wanted>500)status=H1NET_INVALID;
        else {unsigned size=s->info.rx_buffered;if(size>wanted)size=wanted;h1net_put32(out,s->info.id);h1net_put32(out+4,offset);h1net_put32(out+8,size);ring_out(s->rx,s->rx_head,out+12,size);s->rx_head=(s->rx_head+size)%TCP_RING;s->info.rx_buffered-=size;s->info.delivered+=size;*used=12+size;}
    }else status=H1NET_INVALID;
    give();return status;
}
