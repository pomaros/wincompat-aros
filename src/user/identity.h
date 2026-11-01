/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef POM_USER_IDENTITY_H
#define POM_USER_IDENTITY_H
#include <stddef.h>
#include <stdint.h>
#define PU_FIRST 0x20u
#define PU_MAX 32744u
/* Serialized by the resident service. Storage belongs to that service and must
 * outlive all clients. No private object pointer or callback crosses domains. */
struct PUIdentity {
    uint64_t client;
    uint32_t pid, tid;
    uint16_t generation, type;
};
struct PURegistry {
    struct PUIdentity *entries;
    size_t capacity, live;
};
enum PUStatus { PU_OK, PU_INVALID, PU_NOT_FOUND, PU_DENIED, PU_LIMIT };
int pu_init(struct PURegistry *, struct PUIdentity *, size_t);
/* Failed operations leave registry and output arguments unchanged. */
enum PUStatus pu_allocate(struct PURegistry *, uint64_t client, uint32_t pid,
                         uint32_t tid, uint16_t type, uint32_t *handle);
/* Canonical complete handles only. Wine low16/odd aliases need an explicit
 * adapter lookup; they must never silently identify a foreign window. */
enum PUStatus pu_query(const struct PURegistry *, uint32_t handle,
                      struct PUIdentity *identity);
/* Explicit Wine alias resolution, separate from canonical capability queries.
 * Returns the current complete handle and scalar owner; never an object pointer. */
enum PUStatus pu_resolve(const struct PURegistry *, uint32_t handle,
                        uint32_t *canonical, struct PUIdentity *identity);
enum PUStatus pu_release(struct PURegistry *, uint64_t client, uint32_t handle);
/* Client rundown invalidates entries, retaining generation tombstones. */
size_t pu_detach(struct PURegistry *, uint64_t client);
#endif
