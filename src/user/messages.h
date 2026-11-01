/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef POM_USER_MESSAGES_H
#define POM_USER_MESSAGES_H
#include "identity.h"
#define PUM_MAX 256u
enum PUMStatus { PUM_OK, PUM_INVALID, PUM_NOT_FOUND, PUM_DENIED, PUM_PENDING, PUM_LIMIT };
enum PUMOutcome { PUM_SUCCESS, PUM_TIMEOUT, PUM_CANCELLED, PUM_TARGET_GONE };
/* Native scalar envelope only. The Wine adapter must reject pointer-bearing or
 * unimplemented message layouts before submission. No borrowed bytes/callbacks. */
struct PUMessage {
    uint64_t source_client, target_client;
    uint32_t source_tid, target_tid, window, code;
    uint64_t wparam, lparam, deadline_us; /* zero deadline means infinite */
};
struct PUMRecord {
    struct PUMessage message;
    uint64_t token, value;
    uint32_t outcome;
    unsigned active, dispatched, replied, sender_live, receiver_live;
};
struct PUMBroker {
    struct PUMRecord *records;
    size_t capacity, live;
    uint64_t next_token, now_us;
};
struct PUMResult { uint32_t outcome; uint64_t value; };
/* Resident owner supplies storage, retains it across client closure and
 * serializes every call with the canonical identity registry. Client admission
 * and source TID resolution belong to that trusted resident/Native boundary. */
int pum_init(struct PUMBroker *, struct PUMRecord *, size_t);
void pum_tick(struct PUMBroker *, const struct PURegistry *, uint64_t now_us);
enum PUMStatus pum_submit(struct PUMBroker *, const struct PURegistry *,
                         const struct PUMessage *, uint64_t now_us, uint64_t *token);
/* Observe readiness without dispatching or acquiring a receiver lease. */
enum PUMStatus pum_peek(struct PUMBroker *, const struct PURegistry *,
                       uint64_t client, uint32_t tid, uint64_t now_us,
                       uint64_t *token, struct PUMessage *message);
enum PUMStatus pum_take(struct PUMBroker *, const struct PURegistry *,
                       uint64_t client, uint32_t tid, uint64_t now_us,
                       uint64_t *token, struct PUMessage *message);
/* remove0 is early ReplyMessage; remove1 releases the receiver's stack entry.
 * Accepted early results are immutable even after receiver/window teardown. */
enum PUMStatus pum_reply(struct PUMBroker *, const struct PURegistry *,
                        uint64_t client, uint32_t tid, uint64_t token,
                        uint64_t value, unsigned remove, uint64_t now_us);
enum PUMStatus pum_result(struct PUMBroker *, const struct PURegistry *,
                         uint64_t client, uint32_t tid, uint64_t token,
                         unsigned consume, uint64_t now_us, struct PUMResult *);
enum PUMStatus pum_cancel(struct PUMBroker *, uint64_t client, uint32_t tid, uint64_t token);
void pum_retire_window(struct PUMBroker *, uint32_t canonical);
void pum_detach(struct PUMBroker *, uint64_t client);
void pum_retire_thread(struct PUMBroker *, uint64_t client, uint32_t tid);
#endif
