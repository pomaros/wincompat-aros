/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <sys/mman.h>
#include <sched.h>
#include <fcntl.h>

#define THREADS 8
#ifndef LOOPS
#define LOOPS 10000
#endif
#ifndef IO_EVERY
#define IO_EVERY 64
#endif
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static atomic_uint progress[THREADS], done, failed;
static uint64_t monotonic_ms(void)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now)) _exit(7);
    return (uint64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}
static void *worker(void *arg)
{
    unsigned id = (uintptr_t)arg;
    for (unsigned i = 0; i < LOOPS; ++i) {
        pthread_mutex_lock(&lock);
        /* Exercise returns to a thread that owns a userspace lock. A lost
         * continuation otherwise strands all its peers indefinitely. */
        if (syscall(SYS_getpid) <= 0) atomic_store(&failed, 1);
        sched_yield();
#if IO_EVERY > 0
        if (!(i % IO_EVERY)) {
            unsigned char entries[512];
            int fd = open("/home/aros", O_RDONLY | O_DIRECTORY);
            if (fd < 0) atomic_store(&failed, 1);
            else {
                if (syscall(SYS_getdents64, fd, entries, sizeof(entries)) < 0) atomic_store(&failed, 1);
                if (close(fd)) atomic_store(&failed, 1);
            }
            char *p = mmap(0, 8192, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
            if (p == MAP_FAILED) atomic_store(&failed, 1);
            else {
                p[0] = (char)id;
                if (mprotect(p, 4096, PROT_READ) || munmap(p, 8192)) atomic_store(&failed, 1);
            }
        }
#endif
        atomic_fetch_add(&progress[id], 1);
        pthread_mutex_unlock(&lock);
    }
    atomic_fetch_add(&done, 1);
    return 0;
}
int main(void)
{
    pthread_t threads[THREADS];
    for (uintptr_t i = 0; i < THREADS; ++i)
        if (pthread_create(&threads[i], 0, worker, (void *)i)) return 2;
    struct timespec delay = {0, 100000000};
    unsigned previous = 0;
    uint64_t started = monotonic_ms(), advanced = started;
    while (monotonic_ms() - started < 120000 && atomic_load(&done) != THREADS) {
        nanosleep(&delay, 0);
        unsigned total = 0;
        for (unsigned i = 0; i < THREADS; ++i) total += atomic_load(&progress[i]);
        uint64_t now = monotonic_ms();
        if (total != previous) advanced = now;
        if (now - advanced >= 10000) { printf("FAIL stalled owner progress=%u done=%u\n", total, atomic_load(&done)); return 3; }
        previous = total;
    }
    if (atomic_load(&done) != THREADS) { puts("FAIL deadline"); return 4; }
    for (unsigned i = 0; i < THREADS; ++i) {
        if (pthread_join(threads[i], 0) || atomic_load(&progress[i]) != LOOPS) return 5;
    }
    if (atomic_load(&failed)) return 6;
    printf("PASS served lock owner: %u threads, %u iterations each\n", THREADS, LOOPS);
    return 0;
}
