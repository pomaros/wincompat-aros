/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <pthread.h>
#include <stdio.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>

enum { WAITERS = 48, ITERATIONS = 20000 };
static int pipes[WAITERS][2];
static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}
static void *reader(void *arg)
{
    unsigned char b = 0;
    int i = (int)(intptr_t)arg;
    return (void *)(intptr_t)(read(pipes[i][0], &b, 1) != 1 || b != 0xa7);
}
int main(void)
{
    pthread_t threads[WAITERS];
    int active[2];
    if (pipe(active)) return 2;
    for (int i = 0; i < WAITERS; ++i)
        if (pipe(pipes[i]) || pthread_create(&threads[i], NULL, reader, (void *)(intptr_t)i)) return 3;
    usleep(100000);
    double start = now();
    for (int i = 0; i < ITERATIONS; ++i) {
        unsigned char sent = (unsigned char)i, got = 0;
        if (write(active[1], &sent, 1) != 1 || read(active[0], &got, 1) != 1 || got != sent) return 4;
    }
    printf("BENCH pending-io waiters=%d iterations=%d %.6f seconds\n", WAITERS, ITERATIONS, now() - start);
    for (int i = 0; i < WAITERS; ++i) {
        unsigned char b = 0xa7;
        if (write(pipes[i][1], &b, 1) != 1) return 5;
    }
    for (int i = 0; i < WAITERS; ++i) {
        void *result;
        if (pthread_join(threads[i], &result) || result) return 6;
        close(pipes[i][0]); close(pipes[i][1]);
    }
    close(active[0]); close(active[1]);
    puts("BENCH pending-io PASS");
    return 0;
}
