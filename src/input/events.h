/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef WINCOMPAT_INPUT_EVENTS_H
#define WINCOMPAT_INPUT_EVENTS_H
#include <stdint.h>
#include <stddef.h>
enum wc_event_kind {WC_ACTIVATE=1,WC_DEACTIVATE,WC_MOUSEMOVE,WC_MOUSEBUTTON,WC_RAWKEY};
struct wc_input_event {
    uint64_t serial,channel,us;
    uint32_t hwnd,kind,code,qualifier;
    int32_t x,y;
};
struct wc_event_node;
struct wc_event_ops {
    void *opaque;
    void *(*alloc)(void *,size_t);
    void (*free)(void *,void *);
    uint32_t (*ready)(void *,uint64_t,unsigned);
};
struct wc_events {
    struct wc_event_node *head,**tail;
    struct wc_event_ops ops;
    uint64_t next;
    unsigned live,pushed,acked,retired,failed;
};
int wc_events_init(struct wc_events *,const struct wc_event_ops *);
uint32_t wc_events_push(struct wc_events *,const struct wc_input_event *);
uint32_t wc_events_peek(struct wc_events *,uint64_t,struct wc_input_event *);
uint32_t wc_events_ack(struct wc_events *,uint64_t,uint32_t,uint64_t);
uint32_t wc_events_retire(struct wc_events *,uint64_t,uint32_t);
/* Quiesced owner cleanup; reports pending events before discarding them. */
unsigned wc_events_close(struct wc_events *);
#endif
