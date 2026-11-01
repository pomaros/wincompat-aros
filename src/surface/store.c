/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "store.h"
#include <stdlib.h>
#include <string.h>
#define INVALID 0xc000000du
#define BAD_HANDLE 0xc0000008u
#define DENIED 0xc0000022u
#define NO_MEMORY 0xc0000017u
#define LIMIT (32u*1024u*1024u)
struct wc_surface {
    struct wc_surface *next;
    uint64_t token,channel;
    uint32_t hwnd,width,height,l,t,r,b;
    int32_t x,y;
    size_t bytes,total,received;
    unsigned valid;
    unsigned char *pixels,*staging;
};
static uint64_t get(const unsigned char *p)
{uint64_t n=0;for(unsigned i=0;i<8;++i)n|=(uint64_t)p[i]<<(8*i);return n;}
static void put(unsigned char *p,uint64_t n)
{for(unsigned i=0;i<8;++i)p[i]=(unsigned char)(n>>(8*i));}
int wc_surface_init(struct wc_surface_store *s,const struct wc_surface_ops *ops)
{
    if(!s || s->head || s->next || !ops || !ops->alloc || !ops->free || !ops->authorize || !ops->present)return 0;
    s->ops=*ops;s->next=1;return 1;
}
static void abort_upload(struct wc_surface_store *s,struct wc_surface *v)
{
    if(v->staging){s->ops.free(s->ops.opaque,v->staging);s->bytes-=v->total;v->staging=NULL;--s->uploads;}
    v->total=v->received=0;
}
static void release(struct wc_surface_store *s,struct wc_surface *v)
{abort_upload(s,v);s->ops.free(s->ops.opaque,v->pixels);s->bytes-=v->bytes;--s->live;free(v);}
void wc_surface_retire(struct wc_surface_store *s,uint64_t channel,uint32_t hwnd)
{
    struct wc_surface **p=&s->head;
    while(*p){struct wc_surface *v=*p;if(v->channel!=channel || v->hwnd!=hwnd){p=&v->next;continue;}*p=v->next;release(s,v);}
}
void wc_surface_close(struct wc_surface_store *s)
{while(s->head){struct wc_surface *v=s->head;s->head=v->next;release(s,v);}}
uint32_t wc_surface_present(struct wc_surface_store *s,uint64_t channel,uint32_t hwnd)
{
    /* Newest surface wins even before its first upload. Old resize generations
     * cannot paint over the replacement while their references drain. */
    for(struct wc_surface *v=s->head;v;v=v->next)if(v->hwnd==hwnd && v->channel==channel)
        return v->valid?s->ops.present(s->ops.opaque,channel,hwnd,v->pixels,v->width,v->height,v->x,v->y):0;
    return 0;
}
uint32_t wc_surface_packet(struct wc_surface_store *s,uint64_t channel,unsigned char packet[256])
{
    uint64_t w[8];for(unsigned i=0;i<8;++i)w[i]=get(packet+8*i);
    uint32_t status=INVALID;uint64_t token=0;unsigned char chunk[208];
    if(w[1]==6)memcpy(chunk,packet+48,sizeof(chunk));
    memset(packet,0,256);
    if(!s || !s->next || !channel || w[0]!=31 || w[2]>UINT32_MAX)goto done;
    uint32_t hwnd=(uint32_t)w[2];struct wc_surface **link=&s->head,*v;
    if(w[1]==4) {
        if(!w[3] || w[3]>4096 || !w[4] || w[4]>4096 || w[5]>UINT32_MAX || w[6]>UINT32_MAX)goto done;
        size_t bytes=(size_t)w[3]*w[4]*4;
        if(bytes>LIMIT || s->bytes>LIMIT-bytes || s->live>=128 || s->next==UINT64_MAX){status=NO_MEMORY;goto done;}
        status=s->ops.authorize(s->ops.opaque,channel,hwnd);if(status)goto done;
        if(!(v=calloc(1,sizeof(*v)))){status=NO_MEMORY;goto done;}
        v->pixels=s->ops.alloc(s->ops.opaque,bytes);if(!v->pixels){free(v);status=NO_MEMORY;goto done;}
        memset(v->pixels,255,bytes);v->bytes=bytes;v->channel=channel;v->hwnd=hwnd;v->width=(uint32_t)w[3];v->height=(uint32_t)w[4];
        v->x=(int32_t)w[5];v->y=(int32_t)w[6];v->token=s->next++;token=v->token;
        v->next=s->head;s->head=v;++s->live;s->bytes+=bytes;goto done;
    }
    while(*link && (*link)->token!=w[3])link=&(*link)->next;
    v=*link;if(!v){status=w[1]==8?0:BAD_HANDLE;goto done;}
    if(v->channel!=channel || v->hwnd!=hwnd){status=DENIED;goto done;}
    if(w[1]==8){*link=v->next;release(s,v);status=0;goto done;}
    if(w[1]==9){abort_upload(s,v);status=0;goto done;}
    if(w[1]==5) {
        if(v->staging){status=0xc000009eu;goto done;}
        if(w[4]>=w[6] || w[5]>=w[7] || w[6]>v->width || w[7]>v->height)goto done;
        size_t total=(size_t)(w[6]-w[4])*(w[7]-w[5])*4;
        if(total>LIMIT || s->bytes>LIMIT-total){status=NO_MEMORY;goto done;}
        unsigned char *stage=s->ops.alloc(s->ops.opaque,total);if(!stage){status=NO_MEMORY;goto done;}
        v->l=(uint32_t)w[4];v->t=(uint32_t)w[5];v->r=(uint32_t)w[6];v->b=(uint32_t)w[7];v->staging=stage;v->total=total;v->received=0;
        s->bytes+=total;++s->uploads;status=0;goto done;
    }
    if(w[1]==6) {
        if(!v->staging || w[4]!=v->received || !w[5] || w[5]>208 || w[5]>v->total-v->received)goto done;
        memcpy(v->staging+v->received,chunk,(size_t)w[5]);v->received+=(size_t)w[5];status=0;goto done;
    }
    if(w[1]==7) {
        if(!v->staging || v->received!=v->total)goto done;
        size_t stride=(size_t)v->width*4,row=(size_t)(v->r-v->l)*4;
        for(uint32_t y=v->t;y<v->b;++y)memcpy(v->pixels+y*stride+v->l*4,v->staging+(y-v->t)*row,row);
        abort_upload(s,v);v->valid=1;++s->commits;
        status=wc_surface_present(s,channel,hwnd);goto done;
    }
done:put(packet,status);put(packet+8,token);return status;
}
