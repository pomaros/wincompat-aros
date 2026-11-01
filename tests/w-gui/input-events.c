/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "../../src/input/events.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static unsigned allocations,oom,failed,levels[2];
static void *allocate(void *p,size_t n){(void)p;if(oom)return NULL;void *v=malloc(n);if(v)++allocations;return v;}
static void deallocate(void *p,void *v){(void)p;assert(allocations && v);--allocations;free(v);}
static uint32_t ready(void *p,uint64_t channel,unsigned level)
{(void)p;assert(channel==11 || channel==22);if(failed)return 0xc0000001u;levels[channel==22]=level;return 0;}
int main(void)
{
 struct wc_events s={0};struct wc_event_ops ops={NULL,allocate,deallocate,ready};assert(wc_events_init(&s,&ops));
 struct wc_input_event a={0,11,123,0x10028,WC_RAWKEY,0x20,0,7,-9},b=a,out;
 oom=1;assert(wc_events_push(&s,&a)==0xc0000017u && !s.live && !levels[0]);oom=0;
 assert(!wc_events_push(&s,&a) && levels[0]);assert(!wc_events_peek(&s,11,&out));uint64_t first=out.serial;assert(first && out.code==0x20 && out.y==-9);
 b.channel=22;b.hwnd=0x10030;assert(!wc_events_push(&s,&b) && levels[1]);
 assert(!wc_events_push(&s,&a));assert(!wc_events_peek(&s,11,&out) && out.serial==first);
 assert(wc_events_ack(&s,22,a.hwnd,first)==0xc0000022u && s.live==3);
 assert(!wc_events_ack(&s,11,a.hwnd,first) && levels[0]);
 assert(!wc_events_peek(&s,11,&out) && out.serial>first);assert(!wc_events_retire(&s,11,a.hwnd) && !levels[0] && levels[1]);
 assert(!wc_events_peek(&s,22,&out));assert(!wc_events_ack(&s,22,b.hwnd,out.serial) && !levels[1] && !s.live);
 for(unsigned i=0;i<1024;++i)assert(!wc_events_push(&s,&a));assert(wc_events_push(&s,&a)==0xc0000017u && s.live==1024);
 assert(!wc_events_retire(&s,11,a.hwnd) && !allocations && !s.live);
 failed=1;assert(wc_events_push(&s,&a)==0xc0000001u && s.failed && s.live==1);
 assert(wc_events_peek(&s,11,&out)==0xc0000001u);assert(wc_events_close(&s)==1 && !allocations);
 puts("PASS native input FIFO: channel isolation, repeated peek, ordered ack, retirement/rearm, quota/allocation preservation and publication fail-stop");
}
