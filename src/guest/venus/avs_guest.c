/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 John Knipper */

/*
 * The avs interface for a Windows process on AROS: every call goes to the
 * native controller as the private syscall AVS_SYSCALL (avs_wire.h), and
 * data larger than the registers through the client's staging region.
 * Linked into Mesa's Venus driver with its AROS transport.
 */

#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include <venus/avs.h>

#include "avs_wire.h"

/* ntdll's syscall entry (a private export): x8 the number, x9 the caller's
 * return address */
static void *avs_dispatcher(void)
{
    static void *volatile dispatcher;

    if (!dispatcher)
    {
        void **slot = (void **)GetProcAddress(GetModuleHandleA("ntdll.dll"), "__wine_syscall_dispatcher");
        dispatcher = slot ? *slot : NULL;
    }
    return dispatcher;
}

struct avs_client
{
    uint64_t        id;
    uint8_t        *staging;
    atomic_ullong   slots;      /* one bit per staging slot in use */
};

struct avs_reply
{
    uint64_t status, result[3];
};

/* The mailbox the dispatcher used for this thread's last call */
static uint64_t *avs_mailbox(void)
{
    uint64_t *teb;

    __asm__ volatile("mov %0, x18" : "=r"(teb));
    return *(uint64_t **)((uint8_t *)teb + 0x378);
}

static struct avs_reply avs_call(uint64_t op, uint64_t client, uint64_t a2, uint64_t a3,
                                 uint64_t a4, uint64_t a5, uint64_t a6, uint64_t a7)
{
    register uint64_t x0 __asm__("x0") = op;
    register uint64_t x1 __asm__("x1") = client;
    register uint64_t x2 __asm__("x2") = a2;
    register uint64_t x3 __asm__("x3") = a3;
    register uint64_t x4 __asm__("x4") = a4;
    register uint64_t x5 __asm__("x5") = a5;
    register uint64_t x6 __asm__("x6") = a6;
    register uint64_t x7 __asm__("x7") = a7;
    register uint64_t x8 __asm__("x8") = AVS_SYSCALL;
    register void *x16 __asm__("x16") = avs_dispatcher();
    struct avs_reply reply;
    uint64_t *mailbox;

    if (!x16)
        return (struct avs_reply){ .status = 0xc0000002 /* STATUS_NOT_IMPLEMENTED */ };

    /* The dispatcher returns to x30 with x9, the caller's LR, restored */
    __asm__ volatile("mov x9, x30\n\tblr x16"
                     : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3), "+r"(x4), "+r"(x5),
                       "+r"(x6), "+r"(x7), "+r"(x8), "+r"(x16)
                     :
                     : "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x17", "x30",
                       "memory", "cc");
    mailbox = avs_mailbox();
    reply.status = (uint32_t)x0;
    memcpy(reply.result, mailbox + 1, sizeof(reply.result));
    return reply;
}

/* count consecutive staging slots, or -1 when none are free */
static int avs_slots_take(struct avs_client *c, unsigned count)
{
    uint64_t mask = (count >= 64 ? ~0ULL : ((1ULL << count) - 1));

    for (;;)
    {
        uint64_t used = atomic_load(&c->slots);
        unsigned first;

        for (first = 0; first + count <= AVS_STAGING_SLOTS; first++)
            if (!(used & (mask << first)))
                break;
        if (first + count > AVS_STAGING_SLOTS)
        {
            if (count > AVS_STAGING_SLOTS)
                return -1;
            SwitchToThread();
            continue;
        }
        if (atomic_compare_exchange_weak(&c->slots, &used, used | (mask << first)))
            return (int)first;
    }
}

static void avs_slots_give(struct avs_client *c, int first, unsigned count)
{
    uint64_t mask = (count >= 64 ? ~0ULL : ((1ULL << count) - 1));

    atomic_fetch_and(&c->slots, ~(mask << first));
}

static uint8_t *avs_slot(struct avs_client *c, int slot)
{
    return c->staging + (size_t)slot * AVS_STAGING_SLOT_BYTES;
}

static unsigned avs_slots_for(size_t bytes)
{
    return (unsigned)((bytes + AVS_STAGING_SLOT_BYTES - 1) / AVS_STAGING_SLOT_BYTES);
}

struct avs_client *avs_connect(const char *name)
{
    struct avs_client *c = calloc(1, sizeof(*c));
    struct avs_reply r;

    (void)name;
    if (!c)
        return NULL;
    r = avs_call(AVS_OP_CONNECT, 0, 0, 0, 0, 0, 0, 0);
    if (r.status || !r.result[0] || !r.result[1] || r.result[2] != AVS_STAGING_BYTES)
    {
        free(c);
        return NULL;
    }
    c->id = r.result[0];
    c->staging = (uint8_t *)(uintptr_t)r.result[1];
    return c;
}

void avs_disconnect(struct avs_client *c)
{
    avs_call(AVS_OP_DISCONNECT, c->id, 0, 0, 0, 0, 0, 0);
    free(c);
}

bool avs_get_capset(struct avs_client *c, void *capset, size_t size)
{
    int slot;
    struct avs_reply r;

    if (size > AVS_STAGING_SLOT_BYTES || (slot = avs_slots_take(c, 1)) < 0)
        return false;
    r = avs_call(AVS_OP_CAPSET, c->id, (uint64_t)slot, size, 0, 0, 0, 0);
    if (!r.status)
        memcpy(capset, avs_slot(c, slot), size);
    avs_slots_give(c, slot, 1);
    return !r.status;
}

uint32_t avs_max_timelines(struct avs_client *c)
{
    struct avs_reply r = avs_call(AVS_OP_MAX_TIMELINES, c->id, 0, 0, 0, 0, 0, 0);

    return r.status ? 0 : (uint32_t)r.result[0];
}

uint32_t avs_blob_create(struct avs_client *c, uint64_t size, uint64_t blob_id,
                         uint32_t flags, void **addr)
{
    struct avs_reply r = avs_call(AVS_OP_BLOB_CREATE, c->id, size, blob_id, flags, 0, 0, 0);

    if (r.status)
        return 0;
    if (addr)
        *addr = (void *)(uintptr_t)r.result[1];
    return (uint32_t)r.result[0];
}

void avs_blob_unref(struct avs_client *c, uint32_t res_id)
{
    avs_call(AVS_OP_BLOB_UNREF, c->id, res_id, 0, 0, 0, 0, 0);
}

uint32_t avs_sync_create(struct avs_client *c, uint64_t initial)
{
    struct avs_reply r = avs_call(AVS_OP_SYNC_CREATE, c->id, initial, 0, 0, 0, 0, 0);

    return r.status ? 0 : (uint32_t)r.result[0];
}

void avs_sync_unref(struct avs_client *c, uint32_t sync_id)
{
    avs_call(AVS_OP_SYNC_UNREF, c->id, sync_id, 0, 0, 0, 0, 0);
}

uint64_t avs_sync_read(struct avs_client *c, uint32_t sync_id)
{
    struct avs_reply r = avs_call(AVS_OP_SYNC_READ, c->id, sync_id, 0, 0, 0, 0, 0);

    return r.status ? 0 : r.result[0];
}

void avs_sync_write(struct avs_client *c, uint32_t sync_id, uint64_t value)
{
    avs_call(AVS_OP_SYNC_WRITE, c->id, sync_id, value, 0, 0, 0, 0);
}

int avs_sync_wait(struct avs_client *c, bool any, uint64_t timeout_ns,
                  const uint32_t *ids, const uint64_t *values, uint32_t count)
{
    size_t values_at = ((size_t)count * sizeof(*ids) + 7) & ~(size_t)7;
    size_t bytes = values_at + (size_t)count * sizeof(*values);
    unsigned slots = avs_slots_for(bytes ? bytes : 1);
    struct avs_reply r;
    int slot;

    if ((slot = avs_slots_take(c, slots)) < 0)
        return -1;
    memcpy(avs_slot(c, slot), ids, (size_t)count * sizeof(*ids));
    memcpy(avs_slot(c, slot) + values_at, values, (size_t)count * sizeof(*values));
    /* The controller copies the request before it waits: the slot is free
       once the call returns */
    r = avs_call(AVS_OP_SYNC_WAIT, c->id, (uint64_t)slot, count, any, timeout_ns, 0, 0);
    avs_slots_give(c, slot, slots);
    if (r.status)
        return -1;
    return r.result[0] ? 1 : 0;
}

bool avs_submit(struct avs_client *c, const struct avs_batch *batches, uint32_t count)
{
    size_t bytes = (size_t)count * sizeof(struct avs_wire_batch);
    struct avs_wire_batch *wire;
    unsigned slots;
    uint32_t i;
    uint8_t *base;
    size_t at;
    struct avs_reply r;
    int slot;

    for (i = 0; i < count; i++)
        bytes += ((batches[i].cs_size + 7) & ~(size_t)7) +
                 batches[i].sync_count * (sizeof(uint32_t) + sizeof(uint64_t)) + 8;
    slots = avs_slots_for(bytes);
    if ((slot = avs_slots_take(c, slots)) < 0)
        return false;
    base = avs_slot(c, slot);
    wire = (struct avs_wire_batch *)base;
    at = (size_t)count * sizeof(*wire);
    for (i = 0; i < count; i++)
    {
        const struct avs_batch *b = &batches[i];

        wire[i] = (struct avs_wire_batch){
            .cs_offset = at, .cs_size = b->cs_size,
            .ring_idx = b->ring_idx, .timeline = b->timeline, .sync_count = b->sync_count,
        };
        memcpy(base + at, b->cs, b->cs_size);
        at = (at + b->cs_size + 7) & ~(size_t)7;
        wire[i].values_offset = at;
        memcpy(base + at, b->sync_values, b->sync_count * sizeof(uint64_t));
        at += b->sync_count * sizeof(uint64_t);
        wire[i].ids_offset = at;
        memcpy(base + at, b->sync_ids, b->sync_count * sizeof(uint32_t));
        at = (at + b->sync_count * sizeof(uint32_t) + 7) & ~(size_t)7;
    }
    r = avs_call(AVS_OP_SUBMIT, c->id, (uint64_t)slot, count, 0, 0, 0, 0);
    avs_slots_give(c, slot, slots);
    return !r.status;
}
