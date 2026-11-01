/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef WINCOMPAT_SURFACE_STORE_H
#define WINCOMPAT_SURFACE_STORE_H
#include <stdint.h>
#include <stddef.h>
struct wc_surface;
struct wc_surface_ops {
    void *opaque;
    void *(*alloc)(void *,size_t);
    void (*free)(void *,void *);
    uint32_t (*authorize)(void *,uint64_t,uint32_t);
    uint32_t (*present)(void *,uint64_t,uint32_t,const void *,uint32_t,uint32_t,int32_t,int32_t);
};
struct wc_surface_store {
    struct wc_surface_ops ops;
    struct wc_surface *head;
    uint64_t next;
    size_t bytes;
    unsigned live,uploads,commits;
};
int wc_surface_init(struct wc_surface_store *,const struct wc_surface_ops *);
/* Copied256-byte packets, action4 create,5 begin,6 data,7 commit,8 destroy,
 * 9 abort. No pointer is admitted. Only complete uploads alter committed data. */
uint32_t wc_surface_packet(struct wc_surface_store *,uint64_t,unsigned char [256]);
uint32_t wc_surface_present(struct wc_surface_store *,uint64_t,uint32_t);
void wc_surface_retire(struct wc_surface_store *,uint64_t,uint32_t);
void wc_surface_close(struct wc_surface_store *);
#endif
