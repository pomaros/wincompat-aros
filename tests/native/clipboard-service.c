/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <proto/exec.h>
#include <aros/libcall.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include "service.h"
static const char *path;
static struct Library *published_base;
static struct Task *parent_task;
static UQUAD publisher, published_sequence;
static ULONG publisher_window, retired_child_window;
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
        if (request(base, &r, PC_OPEN) != PC_BUSY) goto done;
    } else {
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
    if (pthread_create(&thread, NULL, child, &proof[0])) goto done;
    if (pthread_join(thread, NULL) || !proof[0].ok) goto done;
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
    if (!result) puts("[WCLIPSERVICE] PASS clients=3 joined=2 contention=1 persistent=1 stale=1 clients_left=0 user_identity=1 generation=1 detach=1 users_left=0 resolve=1");
    else printf("[WCLIPSERVICE] FAIL phase=%s\n", phase);
    return result;
}
