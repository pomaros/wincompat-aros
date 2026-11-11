/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#define WORKERS 8
#define CALLS 4096
static pthread_barrier_t barrier;
static atomic_int finished;
static long expected;
static uint64_t elapsed[WORKERS];
static uint64_t now(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) _exit(10);
    return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}
static void *worker(void *arg)
{
    unsigned id = (unsigned)(uintptr_t)arg;
    int rc = pthread_barrier_wait(&barrier);
    if (rc && rc != PTHREAD_BARRIER_SERIAL_THREAD) return (void *)1;
    uint64_t start = now();
    for (unsigned i = 0; i < CALLS; ++i)
        if (syscall(SYS_getpid) != expected) return (void *)2;
    uint64_t end = now();
    if (end < start) return (void *)3;
    elapsed[id] = end - start;
    return NULL;
}
static void *watchdog(void *unused)
{
    (void)unused;
    for (unsigned i = 0; i < 120 && !atomic_load(&finished); ++i) {
        struct timespec t = {0, 500000000};
        nanosleep(&t, NULL);
    }
    if (!atomic_load(&finished)) {
        static const char msg[] = "SERVICE_CONTENTION WATCHDOG\n";
        write(1, msg, sizeof(msg) - 1);
        _exit(124);
    }
    return NULL;
}
int main(void)
{
    pthread_t threads[WORKERS], guard;
    expected = syscall(SYS_getpid);
    if (expected <= 0 || pthread_barrier_init(&barrier, NULL, WORKERS + 1) ||
        pthread_create(&guard, NULL, watchdog, NULL)) return 1;
    for (unsigned i = 0; i < WORKERS; ++i)
        if (pthread_create(&threads[i], NULL, worker, (void *)(uintptr_t)i)) return 2;
    puts("SERVICE_CONTENTION START workers=8 calls_per_worker=4096");
    fflush(stdout);
    uint64_t start = now();
    int rc = pthread_barrier_wait(&barrier);
    if (rc && rc != PTHREAD_BARRIER_SERIAL_THREAD) return 3;
    for (unsigned i = 0; i < WORKERS; ++i) {
        void *result;
        if (pthread_join(threads[i], &result) || result) return 4;
    }
    uint64_t end = now();
    if (end < start) return 5;
    atomic_store(&finished, 1);
    if (pthread_join(guard, NULL) || pthread_barrier_destroy(&barrier)) return 6;
    for (unsigned i = 0; i < WORKERS; ++i)
        printf("SERVICE_CONTENTION worker=%u calls=%u elapsed_us=%llu\n",
               i, CALLS, (unsigned long long)(elapsed[i] / 1000));
    printf("SERVICE_CONTENTION PASS workers=8 calls=32768 joined=9 elapsed_us=%llu\n",
           (unsigned long long)((end - start) / 1000));
    return 0;
}
