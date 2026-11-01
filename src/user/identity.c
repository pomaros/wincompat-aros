/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "identity.h"
int pu_init(struct PURegistry *r, struct PUIdentity *entries, size_t capacity)
{
    if (!r || r->entries || r->capacity || r->live || !entries ||
        !capacity || capacity > PU_MAX) return 0;
    for (size_t i = 0; i < capacity; ++i) entries[i] = (struct PUIdentity){0};
    r->entries = entries;
    r->capacity = capacity;
    return 1;
}
static struct PUIdentity *lookup(const struct PURegistry *r, uint32_t handle)
{
    uint32_t low = handle & 0xffff, generation = handle >> 16;
    if (!r || !r->entries || !generation || generation == 0xffff ||
        low < PU_FIRST || ((low - PU_FIRST) & 1)) return NULL;
    size_t index = (low - PU_FIRST) / 2;
    if (index >= r->capacity) return NULL;
    struct PUIdentity *e = &r->entries[index];
    return e->client && e->generation == generation ? e : NULL;
}
enum PUStatus pu_allocate(struct PURegistry *r, uint64_t client, uint32_t pid,
                         uint32_t tid, uint16_t type, uint32_t *handle)
{
    if (!r || !r->entries || !client || !pid || !tid || !type || !handle)
        return PU_INVALID;
    for (size_t i = 0; i < r->capacity; ++i) {
        struct PUIdentity *e = &r->entries[i];
        if (e->client || e->generation >= 0xfffe) continue;
        ++e->generation;
        e->client = client; e->pid = pid; e->tid = tid; e->type = type;
        ++r->live;
        *handle = ((uint32_t)e->generation << 16) | (PU_FIRST + (uint32_t)i * 2);
        return PU_OK;
    }
    return PU_LIMIT;
}
enum PUStatus pu_query(const struct PURegistry *r, uint32_t handle,
                      struct PUIdentity *identity)
{
    if (!identity) return PU_INVALID;
    struct PUIdentity *e = lookup(r, handle);
    if (!e) return PU_NOT_FOUND;
    *identity = *e;
    return PU_OK;
}
enum PUStatus pu_resolve(const struct PURegistry *r, uint32_t handle,
                        uint32_t *canonical, struct PUIdentity *identity)
{
    uint32_t low = handle & 0xffff, generation = handle >> 16;
    if (!canonical || !identity) return PU_INVALID;
    if (!r || !r->entries || low < PU_FIRST) return PU_NOT_FOUND;
    /* Wine explicitly permits odd low-word aliases and generation wildcards. */
    size_t index = (low - PU_FIRST) / 2;
    if (index >= r->capacity) return PU_NOT_FOUND;
    const struct PUIdentity *e = &r->entries[index];
    if (!e->client || (generation && generation != 0xffff && generation != e->generation))
        return PU_NOT_FOUND;
    *identity = *e;
    *canonical = ((uint32_t)e->generation << 16) | (PU_FIRST + (uint32_t)index * 2);
    return PU_OK;
}
static void retire(struct PURegistry *r, struct PUIdentity *e)
{
    e->client = 0; e->pid = e->tid = 0; e->type = 0;
    --r->live;
}
enum PUStatus pu_release(struct PURegistry *r, uint64_t client, uint32_t handle)
{
    if (!client) return PU_INVALID;
    struct PUIdentity *e = lookup(r, handle);
    if (!e) return PU_NOT_FOUND;
    if (e->client != client) return PU_DENIED;
    retire(r, e);
    return PU_OK;
}
size_t pu_detach(struct PURegistry *r, uint64_t client)
{
    if (!r || !r->entries || !client) return 0;
    size_t count = 0;
    for (size_t i = 0; i < r->capacity; ++i)
        if (r->entries[i].client == client) { retire(r, &r->entries[i]); ++count; }
    return count;
}
