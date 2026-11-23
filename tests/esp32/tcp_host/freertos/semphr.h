/* SPDX-License-Identifier: Apache-2.0
 * H1 ESP32 contributors. SDK import with copyright-holder authorization. */
#include <pthread.h>
#include <stdlib.h>
typedef pthread_mutex_t *SemaphoreHandle_t;
static inline SemaphoreHandle_t xSemaphoreCreateMutex(void){pthread_mutex_t *p=malloc(sizeof *p);if(p)pthread_mutex_init(p,0);return p;}
static inline int xSemaphoreTake(SemaphoreHandle_t p,unsigned wait){(void)wait;return pthread_mutex_lock(p)==0;}
static inline void xSemaphoreGive(SemaphoreHandle_t p){pthread_mutex_unlock(p);}
