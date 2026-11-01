/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef POM_USER_QUEUE_ACTIVITY_H
#define POM_USER_QUEUE_ACTIVITY_H
#include "identity.h"
#define PUQ_MAX 256u
struct PUQueueActivity { uint64_t client, access_us; uint32_t tid, signaled; };
struct PUQueueActivities { struct PUQueueActivity entries[PUQ_MAX]; size_t live; };
/* Trusted Native coordinators publish actual queue state, never caller-supplied
 * Windows timestamps. Queries resolve the current complete WINDOW identity. */
enum PUStatus puq_publish(struct PUQueueActivities *, uint64_t client, uint32_t tid,
                         uint64_t access_us, unsigned signaled, uint64_t now_us);
enum PUStatus puq_hung(const struct PUQueueActivities *, const struct PURegistry *,
                      uint32_t window, uint64_t now_us, unsigned *hung);
void puq_forget(struct PUQueueActivities *, uint64_t client, uint32_t tid);
void puq_detach(struct PUQueueActivities *, uint64_t client);
#endif
