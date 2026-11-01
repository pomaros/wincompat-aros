/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <proto/exec.h>
#include <aros/libcall.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <stdatomic.h>
#include "service.h"
static const char *path;
static struct Library *published_base;
static struct Task *parent_task;
static UQUAD publisher, published_sequence;
static ULONG publisher_window, retired_child_window;
static _Atomic uint64_t message_token;
static const unsigned char payload[] = { 'A',0,'R',0,'O',0,'S',0,0xac,0x20,0,0 };
struct child { int mode, ok; struct Task *task; UQUAD id; };
static ULONG request(struct Library *base, struct PomClipRequest *r, ULONG op)
{
    r->size = sizeof(*r); r->operation = op;
    if (!r->thread) r->thread = 1;
    return AROS_LC1(ULONG, PomClipboardRequest,
        AROS_LCA(struct PomClipRequest *, r, A0), struct Library *, base, 5, PomClipboard);
}
static ULONG user_request(struct Library *base, struct PomUserRequest *r, ULONG op)
{
    r->size = sizeof(*r); r->operation = op;
    return AROS_LC1(ULONG, PomUserRequest,
        AROS_LCA(struct PomUserRequest *, r, A0), struct Library *, base, 6, PomClipboard);
}
static int user_checks(struct Library *base, UQUAD client, int mode)
{
    struct PomUserRequest u = {0};
    u.client = client; u.handle = publisher_window;
    if (user_request(base, &u, PU_QUERY) != (mode ? PU_NOT_FOUND : PU_OK)) return 0;
    if (!mode) {
        ULONG canonical = u.handle;
        u.handle = (u.handle & 0xffff) | 1;
        if (user_request(base, &u, PU_RESOLVE) != PU_OK || u.handle != canonical ||
            u.identity.client != publisher || u.identity.pid != 101 || u.identity.tid != 1001) return 0;
        u.handle |= 0xffff0000;
        if (user_request(base, &u, PU_RESOLVE) != PU_OK || u.handle != canonical) return 0;
    }
    if (!mode && (u.identity.client != publisher || u.identity.pid != 101 || u.identity.tid != 1001)) return 0;
    if (mode) {
        u.handle = retired_child_window;
        if (user_request(base, &u, PU_QUERY) != PU_NOT_FOUND) return 0;
    } else if (user_request(base, &u, PU_RELEASE) != PU_DENIED) return 0;
    u.pid = 102 + mode; u.tid = 1002 + mode; u.type = 1;
    if (user_request(base, &u, PU_ALLOCATE) != PU_OK || u.handle == publisher_window) return 0;
    ULONG first = u.handle;
    u.pid++;
    if (user_request(base, &u, PU_ALLOCATE) != PU_DENIED || u.handle != first) return 0;
    u.pid--;
    if (user_request(base, &u, PU_RELEASE) != PU_OK) return 0;
    if (user_request(base, &u, PU_QUERY) != PU_NOT_FOUND) return 0;
    if (user_request(base, &u, PU_RESOLVE) != PU_NOT_FOUND) return 0;
    if (user_request(base, &u, PU_ALLOCATE) != PU_OK || u.handle == first) return 0;
    ULONG second = u.handle;
    u.handle = first;
    if (user_request(base, &u, PU_QUERY) != PU_NOT_FOUND) return 0;
    u.handle = second;
    if (user_request(base, &u, PU_QUERY) != PU_OK || u.identity.client != client) return 0;
    if (!mode) retired_child_window = second;
    else {
        /* Earlier detachments leave only our identity. Release it and require
         * the authoritative registry live count to reach zero. */
        if (u.live != 1 || user_request(base, &u, PU_RELEASE) != PU_OK || u.live) return 0;
    }
    /* First child leaves second live: PC_DETACH must revoke it. */
    return 1;
}
static ULONG message_request(struct Library *base, struct PomUserMessageRequest *r, ULONG op)
{
    r->size = sizeof(*r); r->operation = op;
    return AROS_LC1(ULONG, PomUserMessageRequest,
        AROS_LCA(struct PomUserMessageRequest *, r, A0), struct Library *, base, 7, PomClipboard);
}
static int message_sender(struct Library *base, UQUAD client)
{
    struct PomUserMessageRequest r = {0};
    r.client = client; r.tid = 1002; r.now_us = 10;
    r.message.window = publisher_window; r.message.code = 0x307; r.message.deadline_us = 1000;
    /* Source provenance comes from the admitted request, not envelope fields. */
    r.message.source_client = 999; r.message.source_tid = 999;
    SetSignal(0, SIGF_SINGLE);
    if (message_request(base, &r, PUM_OP_SEND) != PUM_OK || !r.token) return 0;
    atomic_store_explicit(&message_token, r.token, memory_order_release);
    Signal(parent_task, SIGF_SINGLE); Wait(SIGF_SINGLE);
    r.argument = 1; r.now_us = 40;
    if (message_request(base, &r, PUM_OP_RESULT) != PUM_OK ||
        r.result.outcome != PUM_SUCCESS || r.result.value != UINT64_C(0xfedcba9876543210) || r.live) return 0;
    /* A queued second send must be cancelled by the sender's PC_DETACH. */
    r.now_us = 41;
    return message_request(base, &r, PUM_OP_SEND) == PUM_OK && r.live == 1;
}
static int message_receiver(struct Library *base, struct child *sender)
{
    struct PomUserMessageRequest r = {0};
    Wait(SIGF_SINGLE);
    uint64_t token = atomic_load_explicit(&message_token, memory_order_acquire);
    r.client = publisher; r.tid = 1001; r.now_us = 20;
    if (!token || message_request(base, &r, PUM_OP_PEEK) != PUM_OK || r.token != token ||
        message_request(base, &r, PUM_OP_PEEK) != PUM_OK || r.token != token ||
        message_request(base, &r, PUM_OP_TAKE) != PUM_OK || r.token != token ||
        r.message.source_client != sender->id || r.message.source_tid != 1002 ||
        r.message.target_client != publisher || r.message.target_tid != 1001 ||
        r.message.window != publisher_window || r.message.code != 0x307) return 0;
    r.now_us = 30; r.value = UINT64_C(0xfedcba9876543210); r.argument = 1;
    if (message_request(base, &r, PUM_OP_REPLY) != PUM_OK) return 0;
    Signal(sender->task, SIGF_SINGLE);
    return 1;
}
static int message_terminal_checks(struct Library *base, UQUAD client)
{
    struct PomUserRequest u = {0};
    u.client = client; u.pid = 103; u.tid = 1003; u.type = 1;
    if (user_request(base, &u, PU_ALLOCATE) != PU_OK) return 0;
    struct PomUserMessageRequest r = {0};
    r.client = client; r.tid = 1003; r.now_us = 60;
    r.message.window = u.handle; r.message.code = 0x307; r.message.deadline_us = 100;
    if (message_request(base, &r, PUM_OP_SEND) != PUM_OK) return 0;
    r.now_us = 100; r.argument = 1;
    if (message_request(base, &r, PUM_OP_RESULT) != PUM_OK || r.result.outcome != PUM_TIMEOUT || r.live) return 0;
    r.now_us = 101;
    if (message_request(base, &r, PUM_OP_REPLY) != PUM_NOT_FOUND) return 0;
    r.now_us = 110; r.message.deadline_us = 0;
    if (message_request(base, &r, PUM_OP_SEND) != PUM_OK) return 0;
    r.now_us = 111;
    if (message_request(base, &r, PUM_OP_CANCEL) != PUM_OK) return 0;
    r.now_us = 112;
    if (message_request(base, &r, PUM_OP_RESULT) != PUM_OK || r.result.outcome != PUM_CANCELLED || r.live) return 0;
    r.now_us = 120;
    if (message_request(base, &r, PUM_OP_SEND) != PUM_OK || user_request(base, &u, PU_RELEASE) != PU_OK) return 0;
    r.now_us = 121;
    if (message_request(base, &r, PUM_OP_RESULT) != PUM_OK || r.result.outcome != PUM_TARGET_GONE || r.live) return 0;
    return 1;
}
static void *child(void *arg)
{
    struct child *proof = arg;
    struct PomClipRequest r = {0};
    struct Library *base = OpenLibrary((CONST_STRPTR)path, 1);
    unsigned char bytes[sizeof(payload)];
    int attached = 0, opened = 0;
    proof->task = FindTask(NULL);
    if (!base || base != published_base || proof->task == parent_task) goto done;
    if (request(base, &r, PC_ATTACH) != PC_OK || !r.client || r.client == publisher) goto done;
    attached = 1; proof->id = r.client; r.window = 42;
    if (!user_checks(base, r.client, proof->mode)) goto done;
    if (proof->mode == 0) {
        if (request(base, &r, PC_OPEN) != PC_BUSY || !message_sender(base, r.client)) goto done;
    } else {
        if (!message_terminal_checks(base, r.client)) goto done;
        if (request(base, &r, PC_OPEN) != PC_OK) goto done;
        opened = 1;
        r.format = 13;
        if (request(base, &r, PC_FORMATS) != PC_OK || r.length != 1) goto done;
        r.format = 0; r.bytes = bytes; r.capacity = sizeof(bytes);
        if (request(base, &r, PC_FORMATS) != PC_OK || r.length != 1 || bytes[0] != 13 || bytes[1] || bytes[2] || bytes[3]) goto done;
        r.format = 0;
        if (request(base, &r, PC_ENUM) != PC_OK || r.format != 13) goto done;
        if (request(base, &r, PC_ENUM) != PC_OK || r.format) goto done;
        r.format = 13; r.capacity = 1; r.bytes = bytes; memset(bytes, 0x55, sizeof(bytes));
        if (request(base, &r, PC_GET) != PC_BUFFER_SMALL || r.length != sizeof(payload) || bytes[0] != 0x55) goto done;
        r.capacity = sizeof(bytes);
        if (request(base, &r, PC_GET) != PC_OK || memcmp(bytes, payload, sizeof(bytes)) ||
            r.sequence != published_sequence || r.owner_client || r.owner_window) goto done;
        /* Retired publisher identity cannot acquire the service again. */
        r.client = publisher;
        if (request(base, &r, PC_OPEN) != PC_INVALID) goto done;
        r.client = proof->id;
        if (request(base, &r, PC_EMPTY) != PC_OK || r.sequence == published_sequence) goto done;
        if (request(base, &r, PC_GET) != PC_NOT_FOUND) goto done;
    }
    proof->ok = 1;
done:
    if (base) {
        r.client = proof->id;
        if (opened && request(base, &r, PC_CLOSE) != PC_OK) proof->ok = 0;
        if (attached && (request(base, &r, PC_DETACH) != PC_OK || r.client_count != (proof->mode ? 0 : 1))) proof->ok = 0;
        CloseLibrary(base);
    }
    return NULL;
}
int main(int argc, char **argv)
{
    struct Library *base;
    struct PomClipRequest r = {0};
    struct child proof[2] = {{0}};
    pthread_t thread;
    int attached = 0, result = 20;
    const char *phase = "open";
    if (argc != 2) return 20;
    path = argv[1]; parent_task = FindTask(NULL);
    base = OpenLibrary((CONST_STRPTR)path, 1);
    if (!base) goto done;
    published_base = base;
    phase = "attach";
    if (request(base, &r, PC_ATTACH) != PC_OK || !r.client || r.client_count != 1) goto done;
    attached = 1; publisher = r.client; r.window = 42;
    phase = "user-allocate";
    struct PomUserRequest u = {0};
    u.client = publisher; u.pid = 101; u.tid = 1001; u.type = 1;
    if (user_request(base, &u, PU_ALLOCATE) != PU_OK || u.live != 1) goto done;
    publisher_window = u.handle;
    phase = "queue-activity";
    struct PomUserMessageRequest activity = {0};
    activity.client = publisher; activity.tid = 1001;
    activity.value = 100; activity.argument = 1; activity.now_us = 100;
    if (message_request(base, &activity, PUM_OP_QUEUE_PUBLISH) != PUM_OK || activity.activity_live != 1) goto done;
    activity.message.window = publisher_window; activity.now_us = 5000100;
    if (message_request(base, &activity, PUM_OP_QUEUE_HUNG) != PUM_OK || activity.value) goto done;
    activity.now_us++;
    if (message_request(base, &activity, PUM_OP_QUEUE_HUNG) != PUM_OK || activity.value != 1) goto done;
    activity.value = 100; activity.argument = 0;
    if (message_request(base, &activity, PUM_OP_QUEUE_PUBLISH) != PUM_OK ||
        message_request(base, &activity, PUM_OP_QUEUE_HUNG) != PUM_OK || activity.value) goto done;
    if (message_request(base, &activity, PUM_OP_RETIRE_THREAD) != PUM_OK || activity.activity_live ||
        message_request(base, &activity, PUM_OP_QUEUE_HUNG) != PUM_NOT_FOUND) goto done;
    phase = "publish";
    if (request(base, &r, PC_OPEN) != PC_OK || request(base, &r, PC_EMPTY) != PC_OK) goto done;
    r.format = 13; r.bytes = (APTR)payload; r.length = sizeof(payload);
    if (request(base, &r, PC_PUT) != PC_OK) goto done;
    published_sequence = r.sequence;
    /* Opening the same window from a second thread transfers the open lock.
     * Closing from the previous thread must then be refused. */
    r.thread = 2;
    if (request(base, &r, PC_OPEN) != PC_OK) goto done;
    r.thread = 1;
    if (request(base, &r, PC_CLOSE) != PC_NOT_OPEN) goto done;
    r.thread = 2;
    phase = "contend";
    SetSignal(0, SIGF_SINGLE);
    if (pthread_create(&thread, NULL, child, &proof[0])) goto done;
    if (!message_receiver(base, &proof[0])) goto done;
    if (pthread_join(thread, NULL) || !proof[0].ok) goto done;
    struct PomUserMessageRequest messages = {0};
    messages.client = publisher; messages.tid = 1001; messages.now_us = 50;
    if (message_request(base, &messages, PUM_OP_TAKE) != PUM_PENDING ||
        message_request(base, &messages, PUM_OP_TICK) != PUM_OK || messages.live) goto done;
    /* Detach while open must release the lock, while published bytes survive
     * the last library CloseLibrary and originating task's client retirement. */
    phase = "retire";
    if (request(base, &r, PC_DETACH) != PC_OK || r.client_count) goto done;
    attached = 0; CloseLibrary(base); base = NULL;
    proof[1].mode = 1;
    phase = "reopen-read";
    if (pthread_create(&thread, NULL, child, &proof[1])) goto done;
    if (pthread_join(thread, NULL) || !proof[1].ok || proof[1].id == proof[0].id) goto done;
    result = 0;
done:
    if (base) {
        if (attached) request(base, &r, PC_DETACH);
        CloseLibrary(base);
    }
    if (!result) puts("[WCLIPSERVICE] PASS clients=3 joined=2 contention=1 persistent=1 stale=1 clients_left=0 user_identity=1 generation=1 detach=1 users_left=0 resolve=1 messages=1 messages_left=0 peek=1 activity=1 activities_left=0");
    else printf("[WCLIPSERVICE] FAIL phase=%s\n", phase);
    return result;
}
