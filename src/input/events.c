/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "events.h"
#include <string.h>
#define INVALID 0xc000000du
#define FAILED 0xc0000001u
struct wc_event_node {struct wc_event_node *next;struct wc_input_event event;};
int wc_events_init(struct wc_events *s,const struct wc_event_ops *ops)
{
    if(!s || s->next || s->head || !ops || !ops->alloc || !ops->free || !ops->ready)return 0;
    s->ops=*ops;s->next=1;s->tail=&s->head;return 1;
}
static int pending(struct wc_events *s,uint64_t channel)
{for(struct wc_event_node *n=s->head;n;n=n->next)if(n->event.channel==channel)return 1;return 0;}
static uint32_t ready(struct wc_events *s,uint64_t channel,unsigned value)
{uint32_t status=s->ops.ready(s->ops.opaque,channel,value);if(status)s->failed=1;return status;}
uint32_t wc_events_push(struct wc_events *s,const struct wc_input_event *event)
{
    if(!s || !s->next || s->failed)return FAILED;
    if(!event || !event->channel || !event->hwnd || event->serial || event->kind<WC_ACTIVATE || event->kind>WC_RAWKEY)return INVALID;
    if(s->live>=1024 || s->next==UINT64_MAX)return 0xc0000017u;
    struct wc_event_node *n=s->ops.alloc(s->ops.opaque,sizeof(*n));if(!n)return 0xc0000017u;
    int was_pending=pending(s,event->channel);n->next=NULL;n->event=*event;n->event.serial=s->next++;
    *s->tail=n;s->tail=&n->next;++s->live;++s->pushed;
    return was_pending?0:ready(s,event->channel,1);
}
uint32_t wc_events_peek(struct wc_events *s,uint64_t channel,struct wc_input_event *out)
{
    if(!s || !s->next || s->failed)return FAILED;
    if(!channel || !out)return INVALID;memset(out,0,sizeof(*out));
    for(struct wc_event_node *n=s->head;n;n=n->next)if(n->event.channel==channel){*out=n->event;break;}
    return 0;
}
uint32_t wc_events_ack(struct wc_events *s,uint64_t channel,uint32_t hwnd,uint64_t serial)
{
    if(!s || !s->next || s->failed)return FAILED;
    if(!channel || !hwnd || !serial)return INVALID;
    struct wc_event_node **link=&s->head;
    while(*link && (*link)->event.channel!=channel)link=&(*link)->next;
    struct wc_event_node *n=*link;
    if(!n || n->event.serial!=serial || n->event.hwnd!=hwnd)return 0xc0000022u;
    *link=n->next;if(!*link)s->tail=link;--s->live;++s->acked;s->ops.free(s->ops.opaque,n);
    return pending(s,channel)?0:ready(s,channel,0);
}
uint32_t wc_events_retire(struct wc_events *s,uint64_t channel,uint32_t hwnd)
{
    if(!s || !s->next || s->failed)return FAILED;
    if(!channel || !hwnd)return INVALID;
    struct wc_event_node **link=&s->head;unsigned removed=0;
    while(*link) {
        struct wc_event_node *n=*link;if(n->event.channel!=channel || n->event.hwnd!=hwnd){link=&n->next;continue;}
        *link=n->next;if(!*link)s->tail=link;--s->live;++s->retired;++removed;s->ops.free(s->ops.opaque,n);
    }
    return removed && !pending(s,channel)?ready(s,channel,0):0;
}
unsigned wc_events_close(struct wc_events *s)
{
    unsigned pending=s->live;
    while(s->head){struct wc_event_node *n=s->head;s->head=n->next;s->ops.free(s->ops.opaque,n);--s->live;}
    s->tail=&s->head;return pending;
}
