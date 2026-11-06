/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <pthread.h>
#include <stdio.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#include <stdatomic.h>
#include <string.h>
#include <sys/syscall.h>

enum { WAITERS = 48, ITERATIONS = 20000 };
static int pipes[WAITERS][2];
static int use_futex;
static _Atomic int words[WAITERS], requeued;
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
    if (use_futex) {
        while (!atomic_load(&words[i]))
            if (syscall(SYS_futex, &words[i], 128, 0, NULL, NULL, 0) < 0 && errno != EAGAIN && errno != EINTR)
                return (void *)1;
        return NULL;
    }
    ssize_t n = read(pipes[i][0], &b, 1);
    return (void *)(intptr_t)(i < WAITERS / 2 ? (n != 1 || b != 0xa7) : n != 0);
}
int main(int argc, char **argv)
{
    use_futex = argc == 2 && !strcmp(argv[1], "futex");
    if (argc > 2 || (argc == 2 && !use_futex)) return 1;
    if (use_futex) {
        struct timespec timeout = {0, 20000000};
        double start = now();
        if (syscall(SYS_futex, &requeued, 128, 0, &timeout, NULL, 0) != -1 || errno != ETIMEDOUT || now() - start < .015)
            return 7;
    }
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
    printf("BENCH pending-io mode=%s waiters=%d iterations=%d %.6f seconds\n", use_futex ? "futex" : "pipe", WAITERS, ITERATIONS, now() - start);
    for (int i = 0; i < WAITERS; ++i) {
        if (use_futex) {
            if (i < WAITERS / 2) {
                atomic_store(&words[i], 1);
                if (syscall(SYS_futex, &words[i], 129, 1, NULL, NULL, 0) != 1) return 8;
            } else {
                if (syscall(SYS_futex, &words[i], 131, 0, 1, &requeued, 0) != 1) return 9;
                atomic_store(&words[i], 1);
            }
            continue;
        }
        if (i < WAITERS / 2) {
            unsigned char b = 0xa7;
            if (write(pipes[i][1], &b, 1) != 1) return 5;
        } else {
            if (close(pipes[i][1])) return 11;
            pipes[i][1] = -1;
        }
    }
    if (use_futex && syscall(SYS_futex, &requeued, 129, WAITERS, NULL, NULL, 0) != WAITERS / 2) return 10;
    for (int i = 0; i < WAITERS; ++i) {
        void *result;
        if (pthread_join(threads[i], &result) || result) return 6;
        close(pipes[i][0]); if (pipes[i][1] >= 0) close(pipes[i][1]);
    }
    close(active[0]); close(active[1]);
    puts("BENCH pending-io PASS");
    return 0;
}
