/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Controller-local implementation of the Linux ntsync userspace ABI.
 * All operations run on the controller's serial service loop. */
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include "host.h"

/* Linux UAPI request numbers, with AArch64's generic ioctl encoding. */
#define NT_CREATE_SEM   0x40084e80u
#define NT_SEM_RELEASE  0xc0044e81u
#define NT_WAIT_ANY     0xc0284e82u
#define NT_WAIT_ALL     0xc0284e83u
#define NT_CREATE_MUTEX 0x40084e84u
#define NT_MUTEX_UNLOCK 0xc0084e85u
#define NT_MUTEX_KILL   0x40044e86u
#define NT_CREATE_EVENT 0x40084e87u
#define NT_EVENT_SET    0x80044e88u
#define NT_EVENT_RESET  0x80044e89u
#define NT_EVENT_PULSE  0x80044e8au
#define NT_SEM_READ     0x80084e8bu
#define NT_MUTEX_READ   0x80084e8cu
#define NT_EVENT_READ   0x80084e8du
#define NT_MAX_WAIT 64

enum nt_kind { NT_SEM, NT_MUTEX, NT_EVENT };
struct nt_context { unsigned refs; };
struct nt_object {
    struct nt_context *context;
    enum nt_kind kind;
    uint32_t count, maximum, owner;
    int manual, abandoned;
};
struct nt_args {
    uint64_t timeout, objects;
    uint32_t count, index, flags, owner, alert, pad;
};
_Static_assert(sizeof(struct nt_args) == 40, "ntsync wait ABI");
struct nt_wait {
    struct nt_wait *next;
    struct call *call;
    struct file *device, *objects[NT_MAX_WAIT + 1];
    uint32_t count, owner, index;
    int all, alert, complete, result, queued;
};
static struct nt_wait *waiters;
static unsigned contexts_live, objects_live, waits_blocked, waits_cancelled;

static void context_put(struct nt_context *ctx)
{
    if (!--ctx->refs) { --contexts_live; free(ctx); }
}
long ntsync_open(struct file **out)
{
    struct nt_context *ctx = calloc(1, sizeof(*ctx));
    struct file *f = file_new(F_NTSYNC);
    if (!ctx || !f) { free(ctx); if (f) file_put(f); return -12; }
    ctx->refs = 1; ++contexts_live;
    f->nt = ctx;
    strcpy(f->path, "/dev/ntsync");
    *out = f;
    return 0;
}
void ntsync_release(struct file *f)
{
    if (!f->nt) return;
    if (f->type == F_NTSYNC) context_put(f->nt);
    else {
        struct nt_object *obj = f->nt;
        context_put(obj->context);
        --objects_live; free(obj);
    }
}
void ntsync_forget(struct call *c)
{
    struct nt_wait *w = c->nt_wait;
    if (!w) return;
    struct nt_wait **link = &waiters;
    while (*link && *link != w) link = &(*link)->next;
    if (*link) *link = w->next;
    c->nt_wait = NULL;
    if (w->queued && !w->complete) ++waits_cancelled;
    for (unsigned i = 0; i < w->count + w->alert; ++i) file_put(w->objects[i]);
    file_put(w->device);
    free(w);
}
int ntsync_completed(const struct call *c)
{
    const struct nt_wait *w = c->nt_wait;
    return w && w->complete;
}
/* Object changes award a result in wake_waiters(). Unrelated controller
 * traffic cannot change a registered wait; only its deadline needs polling. */
int ntsync_retry_needed(const struct call *c, uint64_t now)
{
    const struct nt_wait *w = c->nt_wait;
    return !w || w->complete || (c->deadline && now >= c->deadline);
}
static int available(const struct nt_object *o, uint32_t owner)
{
    if (o->kind == NT_MUTEX) return !o->owner || o->owner == owner;
    return o->count != 0;
}
static int acquire(struct nt_object *o, uint32_t owner)
{
    int abandoned = o->abandoned;
    if (o->kind == NT_SEM) --o->count;
    else if (o->kind == NT_EVENT) { if (!o->manual) o->count = 0; }
    else { o->owner = owner; ++o->count; o->abandoned = 0; }
    return abandoned;
}
/* A successful wait owns its result before another controller operation runs.
 * In particular, reset/pulse cannot withdraw a wake already awarded. */
static void try_wait(struct nt_wait *w)
{
    if (w->complete) return;
    if (w->queued && w->call->deadline && now_us() >= w->call->deadline) {
        w->complete = 1; w->result = -110; return;
    }
    if (w->all) {
        unsigned i;
        for (i = 0; i < w->count; ++i)
            if (!available(w->objects[i]->nt, w->owner)) break;
        if (i == w->count) {
            for (i = 0; i < w->count; ++i) {
                struct nt_object *o = w->objects[i]->nt;
                if (o->kind == NT_MUTEX && o->count == UINT32_MAX) {
                    w->result = -75; w->complete = 1; return;
                }
            }
            int abandoned = 0;
            for (i = 0; i < w->count; ++i) abandoned |= acquire(w->objects[i]->nt, w->owner);
            w->index = 0; w->result = abandoned ? -130 : 0; w->complete = 1;
            return;
        }
    }
    unsigned start = w->all ? w->count : 0;
    for (unsigned i = start; i < w->count + w->alert; ++i) {
        struct nt_object *o = w->objects[i]->nt;
        if (!available(o, w->owner)) continue;
        if (o->kind == NT_MUTEX && o->count == UINT32_MAX) w->result = -75;
        else w->result = acquire(o, w->owner) ? -130 : 0;
        w->index = i; w->complete = 1;
        return;
    }
}
static void wake_waiters(void)
{
    for (struct nt_wait *w = waiters; w; w = w->next) try_wait(w);
    changed();
}
static long create_object(struct call *c, struct file *device, uint32_t request, uint64_t address)
{
    uint32_t args[2];
    if (!mm_read(c->p->mm, address, args, sizeof(args))) return -14;
    if (request == NT_CREATE_SEM && args[0] > args[1]) return -22;
    if (request == NT_CREATE_MUTEX && !!args[0] != !!args[1]) return -22;
    struct nt_object *o = calloc(1, sizeof(*o));
    struct file *f = file_new(F_NTOBJ);
    if (!o || !f) { free(o); if (f) file_put(f); return -12; }
    o->context = device->nt; ++objects_live;
    ++o->context->refs;
    if (request == NT_CREATE_SEM) { o->kind = NT_SEM; o->count = args[0]; o->maximum = args[1]; }
    else if (request == NT_CREATE_MUTEX) { o->kind = NT_MUTEX; o->owner = args[0]; o->count = args[1]; }
    else { o->kind = NT_EVENT; o->manual = !!args[0]; o->count = !!args[1]; }
    f->nt = o; f->flags = 2;
    strcpy(f->path, "anon_inode:[ntsync]");
    int fd = fd_alloc(c->p, 0, f, 1);
    if (fd < 0) file_put(f);
    return fd;
}
static long wait_objects(struct call *c, struct file *device, uint32_t request, uint64_t address)
{
    struct nt_wait *w = c->nt_wait;
    if (!w) {
        struct nt_args a;
        int32_t fds[NT_MAX_WAIT];
        if (!mm_read(c->p->mm, address, &a, sizeof(a))) return -14;
        if (a.count > NT_MAX_WAIT || a.pad || (a.flags & ~1u) || !a.owner) return -22;
        if (a.count && !mm_read(c->p->mm, a.objects, fds, a.count * sizeof(*fds))) return -14;
        /* Validate the output field while leaving its caller-supplied value intact. */
        if (address > UINT64_MAX - 20 || !mm_write(c->p->mm, address + 20, &a.index, 4)) return -14;
        w = calloc(1, sizeof(*w));
        if (!w) return -12;
        w->call = c; w->device = file_get(device); w->owner = a.owner;
        w->all = request == NT_WAIT_ALL;
        c->nt_wait = w;
        for (unsigned i = 0; i < a.count + !!a.alert; ++i) {
            int fd = i < a.count ? fds[i] : (int)a.alert;
            struct file *f = fd_get(c->p, fd);
            struct nt_object *o = f && f->type == F_NTOBJ ? f->nt : NULL;
            if (!o || o->context != device->nt || (i == a.count && o->kind != NT_EVENT)) {
                ntsync_forget(c); return -22;
            }
            if (w->all) for (unsigned j = 0; j < i; ++j) if (w->objects[j] == f) {
                ntsync_forget(c); return -22;
            }
            w->objects[w->count++] = file_get(f);
        }
        w->count = a.count; w->alert = !!a.alert;
        struct nt_wait **tail = &waiters;
        while (*tail) tail = &(*tail)->next;
        *tail = w;
        if (a.timeout != UINT64_MAX) {
            uint64_t us = a.timeout / 1000 + !!(a.timeout % 1000);
            uint64_t now = now_us(), base = (a.flags & 1) ? realtime_us() : now;
            c->deadline = us > base ? now + (us - base) : now;
            if (!c->deadline) c->deadline = 1;
        }
    }
    try_wait(w);
    if (w->complete) {
        long result = w->result;
        if ((result == 0 || result == -130) && !mm_write(c->p->mm, address + 20, &w->index, 4)) result = -14;
        ntsync_forget(c);
        changed();
        return result;
    }
    if (c->deadline && now_us() >= c->deadline) { w->complete = 1; w->result = -110; ntsync_forget(c); return -110; }
    if (!w->queued) ++waits_blocked;
    w->queued = 1;
    return BLOCK;
}
long ntsync_ioctl(struct call *c, struct file *f, uint32_t request, uint64_t address)
{
    if (c->nt_wait) {
        struct nt_wait *w = c->nt_wait;
        return wait_objects(c, w->device, request, address);
    }
    if (f->type == F_NTSYNC) {
        switch (request) {
        case NT_CREATE_SEM: case NT_CREATE_MUTEX: case NT_CREATE_EVENT:
            return create_object(c, f, request, address);
        case NT_WAIT_ANY: case NT_WAIT_ALL:
            return wait_objects(c, f, request, address);
        default: return -25;
        }
    }
    struct nt_object *o = f->nt;
    uint32_t args[2] = {0, 0}, previous;
    switch (request) {
    case NT_SEM_READ:
        if (o->kind != NT_SEM) return -25;
        args[0] = o->count; args[1] = o->maximum;
        return mm_write(c->p->mm, address, args, 8) ? 0 : -14;
    case NT_MUTEX_READ:
        if (o->kind != NT_MUTEX) return -25;
        args[0] = o->owner; args[1] = o->count;
        if (!mm_write(c->p->mm, address, args, 8)) return -14;
        return o->abandoned ? -130 : 0;
    case NT_EVENT_READ:
        if (o->kind != NT_EVENT) return -25;
        args[0] = o->manual; args[1] = !!o->count;
        return mm_write(c->p->mm, address, args, 8) ? 0 : -14;
    case NT_SEM_RELEASE:
        if (o->kind != NT_SEM) return -25;
        if (!mm_read(c->p->mm, address, args, 4)) return -14;
        if (args[0] > o->maximum - o->count) return -75;
        previous = o->count;
        if (!mm_write(c->p->mm, address, &previous, 4)) return -14;
        o->count += args[0]; wake_waiters(); return 0;
    case NT_MUTEX_UNLOCK:
        if (o->kind != NT_MUTEX) return -25;
        if (!mm_read(c->p->mm, address, args, 8)) return -14;
        if (!args[0]) return -22;
        if (args[0] != o->owner) return -1;
        args[1] = o->count;
        if (!mm_write(c->p->mm, address, args, 8)) return -14;
        if (!--o->count) o->owner = 0;
        wake_waiters(); return 0;
    case NT_MUTEX_KILL:
        if (o->kind != NT_MUTEX) return -25;
        if (!mm_read(c->p->mm, address, args, 4)) return -14;
        if (!args[0]) return -22;
        if (args[0] != o->owner) return -1;
        o->owner = o->count = 0; o->abandoned = 1;
        wake_waiters(); return 0;
    case NT_EVENT_SET: case NT_EVENT_RESET: case NT_EVENT_PULSE:
        if (o->kind != NT_EVENT) return -25;
        previous = !!o->count;
        if (!mm_write(c->p->mm, address, &previous, 4)) return -14;
        o->count = request != NT_EVENT_RESET;
        if (o->count) wake_waiters();
        if (request == NT_EVENT_PULSE) o->count = 0;
        changed(); return 0;
    default: return -25;
    }
}

void ntsync_report(void)
{
    unsigned active = 0;
    for (struct nt_wait *w = waiters; w; w = w->next) ++active;
    LOG("[LX] ntsync contexts=%u objects=%u active_waits=%u blocked=%u cancelled=%u\n",
        contexts_live, objects_live, active, waits_blocked, waits_cancelled);
}
