/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>
static atomic_int finished;
static void *worker(void *unused)
{
    (void)unused;
    for (unsigned i = 0; i < 4096; ++i)
        if (sched_yield()) return (void *)1;
    return NULL;
}
static void *watchdog(void *unused)
{
    (void)unused;
    for (unsigned i = 0; i < 120 && !atomic_load(&finished); ++i) {
        struct timespec t = {0, 500000000}; nanosleep(&t, NULL);
    }
    if (!atomic_load(&finished)) _exit(124);
    return NULL;
}
int main(void)
{
    struct rusage usage;
    /* Unsupported accounting must be reported, not fabricated as zero.
     * Wine skips its switch-count comparison on this error. */
    errno = 0;
    if (getrusage(RUSAGE_THREAD, &usage) != -1 || errno != ENOSYS) return 1;
    pthread_t threads[4], guard;
    if (pthread_create(&guard, NULL, watchdog, NULL)) return 2;
    for (unsigned i = 0; i < 4; ++i)
        if (pthread_create(&threads[i], NULL, worker, NULL)) return 3;
    for (unsigned i = 0; i < 4; ++i) {
        void *result;
        if (pthread_join(threads[i], &result) || result) return 4;
    }
    atomic_store(&finished, 1);
    if (pthread_join(guard, NULL)) return 5;
    puts("YIELD_ACCOUNTING PASS unsupported_accounting workers=4 yields=16384 joined=5");
    return 0;
}
