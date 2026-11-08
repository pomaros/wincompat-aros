/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Per-process Linux descriptors. Storage grows only as descriptors are used;
 * reducing RLIMIT_NOFILE never invalidates an existing descriptor. */
#include "host.h"
#include <stdlib.h>
#include <string.h>

static int fd_reserve(struct proc *p, unsigned fd)
{
    if (fd < p->fd_capacity) return 0;
    unsigned cap = p->fd_capacity ? p->fd_capacity : 32;
    while (cap <= fd) cap *= 2;
    struct fdslot *slots = realloc(p->fds, cap * sizeof(*slots));
    if (!slots) return -12;
    memset(slots + p->fd_capacity, 0, (cap - p->fd_capacity) * sizeof(*slots));
    p->fds = slots;
    p->fd_capacity = cap;
    return 0;
}

struct file *fd_get(struct proc *p, long fd)
{
    return fd >= 0 && (unsigned long)fd < p->fd_capacity ? p->fds[fd].f : NULL;
}

/* Consumes the caller's reference on success only. */
int fd_alloc(struct proc *p, int from, struct file *f, int cloexec)
{
    if (from < 0) return -22;
    unsigned fd = (unsigned)from > p->fd_hint ? (unsigned)from : p->fd_hint;
    for (; fd < p->fd_limit; ++fd) {
        if (fd < p->fd_capacity && p->fds[fd].f) continue;
        int rc = fd_reserve(p, fd);
        if (rc) return rc;
        p->fds[fd].f = f;
        p->fds[fd].cloexec = cloexec;
        if (fd == p->fd_hint) p->fd_hint = fd + 1;
        return (int)fd;
    }
    return -24;
}

void fd_close(struct proc *p, int fd)
{
    struct file *f = fd_get(p, fd);
    if (!f) return;
    p->fds[fd].f = NULL;
    p->fds[fd].cloexec = 0;
    if ((unsigned)fd < p->fd_hint) p->fd_hint = (unsigned)fd;
    file_put(f);
}

/* dup3 takes a borrowed source description, retaining it before replacement. */
int fd_install(struct proc *p, unsigned fd, struct file *f, int cloexec)
{
    if (fd >= p->fd_limit) return -9;
    int rc = fd_reserve(p, fd);
    if (rc) return rc;
    file_get(f);
    fd_close(p, (int)fd);
    p->fds[fd].f = f;
    p->fds[fd].cloexec = cloexec;
    if (fd == p->fd_hint) p->fd_hint = fd + 1;
    return (int)fd;
}

void fd_destroy(struct proc *p)
{
    for (unsigned fd = 0; fd < p->fd_capacity; ++fd) fd_close(p, (int)fd);
    free(p->fds);
    p->fds = NULL;
    p->fd_capacity = p->fd_hint = 0;
}

int fd_copy(struct proc *dst, const struct proc *src)
{
    struct fdslot *slots = NULL;
    if (src->fd_capacity) {
        slots = malloc(src->fd_capacity * sizeof(*slots));
        if (!slots) return -12;
        memcpy(slots, src->fds, src->fd_capacity * sizeof(*slots));
        for (unsigned fd = 0; fd < src->fd_capacity; ++fd)
            if (slots[fd].f) file_get(slots[fd].f);
    }
    fd_destroy(dst);
    dst->fds = slots;
    dst->fd_capacity = src->fd_capacity;
    dst->fd_hint = src->fd_hint;
    dst->fd_limit = src->fd_limit;
    dst->fd_max = src->fd_max;
    return 0;
}

long fd_set_limits(struct proc *p, uint64_t soft, uint64_t hard)
{
    if (soft > hard) return -22;
    if (hard > MAX_FDS || hard > p->fd_max) return -1;
    p->fd_limit = soft;
    p->fd_max = hard;
    return 0;
}
