/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef POM_USER_REQUEST_H
#define POM_USER_REQUEST_H
#include "identity.h"
enum PUOperation { PU_ALLOCATE = 1, PU_QUERY, PU_RELEASE, PU_RESOLVE };
/* Trusted Native coordinators only; the resident service copies scalar results.
 * Client identities are issued by PC_ATTACH and retired by PC_DETACH. */
struct PomUserRequest {
    uint32_t size, operation;
    uint64_t client;
    uint32_t handle, pid, tid;
    uint16_t type, reserved;
    struct PUIdentity identity;
    uint32_t live;
};
#endif
