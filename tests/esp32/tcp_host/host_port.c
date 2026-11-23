/* SPDX-License-Identifier: Apache-2.0
 * H1 ESP32 contributors. SDK import with copyright-holder authorization. */
/* POSIX equivalents of the task/mutex/timer/Wi-Fi boundaries only.
 * The TCP worker, ring buffers, wire server and C client are production files. */
#include "h1net_platform.h"
#include "h1net_tcp.h"
#include <assert.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
typedef struct {void (*function)(void *);void *arg;} task;
static void *start(void *p){task t=*(task *)p;free(p);t.function(t.arg);return 0;}
int xTaskCreate(void (*fn)(void *),const char *name,unsigned stack,void *arg,unsigned priority,void *handle)
{(void)name;(void)stack;(void)priority;(void)handle;task *t=malloc(sizeof *t);if(!t)return 0;*t=(task){fn,arg};pthread_t thread;if(pthread_create(&thread,0,start,t)){free(t);return 0;}pthread_detach(thread);return 1;}
void vTaskDelete(void *unused){(void)unused;pthread_exit(0);}
int64_t esp_timer_get_time(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return(int64_t)t.tv_sec*1000000+t.tv_nsec/1000;}
static int wifi=1;
bool h1net_wifi_connected(void){return __atomic_load_n(&wifi,__ATOMIC_SEQ_CST)!=0;}
void host_wifi(int value){__atomic_store_n(&wifi,value,__ATOMIC_SEQ_CST);}
static h1net_server server;static h1net_parser parser;static h1net_client client;
static uint8_t response[H1NET_MAX_FRAME];static unsigned response_size,response_at;
static uint16_t reset(void *p){(void)p;h1net_tcp_disconnected();return 0;}
static void caps(void *p,uint32_t out[4]){(void)p;out[0]=1;out[1]=4;out[2]=8192;out[3]=0;}
static void received(void *context,const h1net_frame *frame)
{(void)context;assert(response_at==response_size);response_at=0;response_size=h1net_server_dispatch(&server,frame,response,sizeof response);assert(response_size);}
static int write_bytes(void *context,const uint8_t *data,unsigned n)
{(void)context;if(n>17)n=17;h1net_parser_feed(&parser,data,n,received,0);return(int)n;}
static int read_bytes(void *context,uint8_t *data,unsigned n)
{(void)context;if(n>11)n=11;if(n>response_size-response_at)n=response_size-response_at;memcpy(data,response+response_at,n);response_at+=n;return(int)n;}
static int finish(void *p){(void)p;return 1;}
static void idle(void *p){(void)p;struct timespec t={0,1000000};nanosleep(&t,0);}
static uint32_t millis(void *p){(void)p;return(uint32_t)(esp_timer_get_time()/1000);}
void *host_init(void)
{
    h1net_tcp_init();h1net_backend backend={.reset=reset,.capabilities=caps,.stream=h1net_tcp_dispatch};h1net_server_init(&server,&backend);h1net_parser_init(&parser);
    h1net_io io={0,write_bytes,read_bytes,finish,idle,millis};h1net_client_init(&client,&io,2500);return &client;
}
unsigned host_remote_status(void){return client.remote_status;}
