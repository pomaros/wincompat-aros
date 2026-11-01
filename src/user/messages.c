/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "messages.h"
static int valid(const struct PUMBroker *b) { return b && b->records && b->capacity; }
int pum_init(struct PUMBroker *b, struct PUMRecord *records, size_t capacity)
{
    if (!b || b->records || b->capacity || b->live || b->next_token || b->now_us ||
        !records || !capacity || capacity > PUM_MAX) return 0;
    for (size_t i = 0; i < capacity; ++i) records[i] = (struct PUMRecord){0};
    b->records = records; b->capacity = capacity; b->next_token = 1;
    return 1;
}
static void reclaim(struct PUMBroker *b, struct PUMRecord *r)
{
    if (r->active && !r->sender_live && !r->receiver_live) {
        r->active = 0; --b->live;
    }
}
static void fail(struct PUMRecord *r, uint32_t outcome)
{
    if (!r->replied) { r->replied = 1; r->outcome = outcome; r->value = 0; }
    r->receiver_live = 0;
}
static struct PUMRecord *find(struct PUMBroker *b, uint64_t token)
{
    if (valid(b) && token) for (size_t i = 0; i < b->capacity; ++i)
        if (b->records[i].active && b->records[i].token == token) return &b->records[i];
    return NULL;
}
void pum_tick(struct PUMBroker *b, const struct PURegistry *users, uint64_t now)
{
    if (!valid(b)) return;
    /* A trusted coordinator may have sampled before a preemption. Never move
     * the shared clock backwards or extend an accepted absolute deadline. */
    if (now > b->now_us) b->now_us = now;
    if (!b->live) return;
    for (size_t i = 0; i < b->capacity; ++i) {
        struct PUMRecord *r = &b->records[i]; struct PUIdentity owner;
        if (!r->active) continue;
        if (pu_query(users, r->message.window, &owner) != PU_OK || owner.type != 1 ||
            owner.client != r->message.target_client || owner.tid != r->message.target_tid)
            fail(r, PUM_TARGET_GONE);
        else if (!r->replied && r->message.deadline_us && b->now_us >= r->message.deadline_us)
            fail(r, PUM_TIMEOUT);
        reclaim(b, r);
    }
}
enum PUMStatus pum_submit(struct PUMBroker *b, const struct PURegistry *users,
                         const struct PUMessage *message, uint64_t now, uint64_t *token)
{
    struct PUIdentity owner;
    if (!valid(b) || !message || !token || !message->source_client || !message->source_tid)
        return PUM_INVALID;
    struct PUMessage proposal = *message; message = &proposal;
    pum_tick(b, users, now);
    if (pu_query(users, message->window, &owner) != PU_OK || owner.type != 1)
        return PUM_NOT_FOUND;
    if ((message->target_client && message->target_client != owner.client) ||
        (message->target_tid && message->target_tid != owner.tid)) return PUM_DENIED;
    if (!owner.tid || (message->deadline_us && message->deadline_us <= b->now_us)) return PUM_INVALID;
    if (!b->next_token || b->live == b->capacity) return PUM_LIMIT;
    for (size_t i = 0; i < b->capacity; ++i) if (!b->records[i].active) {
        struct PUMRecord *r = &b->records[i];
        *r = (struct PUMRecord){0}; r->message = *message;
        r->message.target_client = owner.client; r->message.target_tid = owner.tid;
        r->token = b->next_token++; r->active = r->sender_live = 1;
        ++b->live; *token = r->token;
        return PUM_OK;
    }
    return PUM_LIMIT;
}
static enum PUMStatus receive(struct PUMBroker *b, const struct PURegistry *users,
                       uint64_t client, uint32_t tid, uint64_t now,
                       uint64_t *token, struct PUMessage *message, unsigned dispatch)
{
    struct PUMRecord *first = NULL;
    if (!valid(b) || !client || !tid || !token || !message) return PUM_INVALID;
    pum_tick(b, users, now);
    if (!b->live) return PUM_PENDING;
    for (size_t i = 0; i < b->capacity; ++i) {
        struct PUMRecord *r = &b->records[i];
        if (r->active && !r->dispatched && !r->replied &&
            r->message.target_client == client && r->message.target_tid == tid &&
            (!first || r->token < first->token)) first = r;
    }
    if (!first) return PUM_PENDING;
    if (dispatch) first->dispatched = first->receiver_live = 1;
    *token = first->token; *message = first->message;
    return PUM_OK;
}
enum PUMStatus pum_peek(struct PUMBroker *b, const struct PURegistry *users,
                       uint64_t client, uint32_t tid, uint64_t now,
                       uint64_t *token, struct PUMessage *message)
{ return receive(b, users, client, tid, now, token, message, 0); }
enum PUMStatus pum_take(struct PUMBroker *b, const struct PURegistry *users,
                       uint64_t client, uint32_t tid, uint64_t now,
                       uint64_t *token, struct PUMessage *message)
{ return receive(b, users, client, tid, now, token, message, 1); }
enum PUMStatus pum_reply(struct PUMBroker *b, const struct PURegistry *users,
                        uint64_t client, uint32_t tid, uint64_t token,
                        uint64_t value, unsigned remove, uint64_t now)
{
    if (!valid(b) || !client || !tid || remove > 1) return PUM_INVALID;
    pum_tick(b, users, now);
    struct PUMRecord *r = find(b, token);
    if (!r || !r->receiver_live) return PUM_NOT_FOUND;
    if (r->message.target_client != client || r->message.target_tid != tid) return PUM_DENIED;
    if (!r->replied) { r->replied = 1; r->outcome = PUM_SUCCESS; r->value = value; }
    if (remove) r->receiver_live = 0;
    reclaim(b, r);
    return PUM_OK;
}
enum PUMStatus pum_result(struct PUMBroker *b, const struct PURegistry *users,
                         uint64_t client, uint32_t tid, uint64_t token,
                         unsigned consume, uint64_t now, struct PUMResult *out)
{
    if (!valid(b) || !client || !tid || consume > 1 || !out) return PUM_INVALID;
    pum_tick(b, users, now);
    struct PUMRecord *r = find(b, token);
    if (!r || !r->sender_live) return PUM_NOT_FOUND;
    if (r->message.source_client != client || r->message.source_tid != tid) return PUM_DENIED;
    if (!r->replied) return PUM_PENDING;
    *out = (struct PUMResult){r->outcome, r->value};
    if (consume) r->sender_live = 0;
    reclaim(b, r);
    return PUM_OK;
}
enum PUMStatus pum_cancel(struct PUMBroker *b, uint64_t client, uint32_t tid, uint64_t token)
{
    if (!valid(b) || !client || !tid) return PUM_INVALID;
    struct PUMRecord *r = find(b, token);
    if (!r || !r->sender_live) return PUM_NOT_FOUND;
    if (r->message.source_client != client || r->message.source_tid != tid) return PUM_DENIED;
    fail(r, PUM_CANCELLED);
    return PUM_OK;
}
void pum_retire_window(struct PUMBroker *b, uint32_t handle)
{
    if (!valid(b)) return;
    for (size_t i = 0; i < b->capacity; ++i) {
        struct PUMRecord *r = &b->records[i];
        if (r->active && r->message.window == handle) { fail(r, PUM_TARGET_GONE); reclaim(b, r); }
    }
}
static void retire_endpoint(struct PUMBroker *b, uint64_t client, uint32_t tid)
{
    if (!valid(b) || !client) return;
    for (size_t i = 0; i < b->capacity; ++i) {
        struct PUMRecord *r = &b->records[i];
        if (!r->active) continue;
        if (r->message.source_client == client && (!tid || r->message.source_tid == tid)) {
            r->sender_live = 0; fail(r, PUM_CANCELLED);
        }
        if (r->message.target_client == client && (!tid || r->message.target_tid == tid))
            fail(r, PUM_TARGET_GONE);
        reclaim(b, r);
    }
}
void pum_detach(struct PUMBroker *b, uint64_t client) { retire_endpoint(b, client, 0); }
void pum_retire_thread(struct PUMBroker *b, uint64_t client, uint32_t tid)
{ if (tid) retire_endpoint(b, client, tid); }
