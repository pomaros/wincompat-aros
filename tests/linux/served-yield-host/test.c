/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <assert.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
struct AROSRestrictedWork { unsigned char bytes[256]; uint64_t length, token, channel; };
struct thread {
    uint64_t channel;
    unsigned char reply[256];
    int reply_ready;
    pthread_mutex_t *reply_lock;
    pthread_cond_t *reply_wake;
};
static struct thread *serving, *current;
static uint64_t prof_api_us[1], prof_api_n[1], loop_count, world_changes, pending_deadline;
enum { API_TAKE };
static int locked, yields;
static uint64_t profile_now(void) { return 0; }
static uint64_t now_us(void) { return 1; }
static void big_lock(void) { assert(!locked); locked = 1; }
static void big_unlock(void) { assert(locked); locked = 0; }
void KrnSwitch(void) { assert(!locked); ++yields; }
static void retry_pending(int audit) { (void)audit; assert(locked); }
static void handle(struct AROSRestrictedWork *work)
{
    assert(locked);
    memset(work->bytes, 0, sizeof(work->bytes));
    if (serving) {
        assert(serving == current);
        memcpy(serving->reply, work->bytes, sizeof(serving->reply));
        serving->reply_ready = 1;
    }
}
#include "actual.inc"
int main(void)
{
    struct thread t = { .channel = 7 };
    current = &t;
    const uint64_t requests[][2] = {{1, 124}, {1, 172}, {2, 124}, {3, 124}};
    for (unsigned i = 0; i < 4; ++i) {
        uint64_t bytes[32] = {requests[i][0], requests[i][1]};
        yields = 0;
        assert(serve_call(&t, (unsigned char *)bytes) == 1);
        assert(!locked && !serving && bytes[0] == 0);
        assert(yields == (i == 0));
    }
    puts("SERVED_YIELD HOST_PASS yield_after_unlock ordinary_start_fault_unchanged");
    return 0;
}
