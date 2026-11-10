/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * What one Linux system call costs under the personality, in microseconds:
 * a call that does nothing, the clock, a pipe round trip between two
 * processes (the shape of a Wine server request), a pipe round trip between
 * two threads, and a first touch of fresh memory. Prints one line per
 * measure and "CALLBENCH DONE" last. Runs in a few seconds. */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static double now_us(void)
{
    struct timespec t;
    syscall(SYS_clock_gettime, CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e6 + t.tv_nsec / 1e3;
}
static void report(const char *what, double us, long n, const char *unit)
{
    printf("CALLBENCH %-28s %8.2f us per %s (%ld in %.0f ms)\n", what, us / n, unit, n, us / 1000);
    fflush(stdout);
}
static int there[2], back[2];
static void *echo(void *unused)
{
    char c;
    (void)unused;
    while (read(there[0], &c, 1) == 1 && c) if (write(back[1], &c, 1) != 1) break;
    return NULL;
}
static double ping(long n)
{
    char c = 1;
    double start = now_us();
    for (long i = 0; i < n; ++i)
        if (write(there[1], &c, 1) != 1 || read(back[0], &c, 1) != 1) { perror("ping"); exit(1); }
    return now_us() - start;
}

int main(int argc, char **argv)
{
    long n = argc > 1 ? atol(argv[1]) : 20000;
    double start = now_us();
    for (long i = 0; i < n; ++i) syscall(SYS_getppid);
    report("empty call (getppid)", now_us() - start, n, "call");

    struct timespec t;
    start = now_us();
    for (long i = 0; i < n; ++i) clock_gettime(CLOCK_MONOTONIC, &t);
    report("clock_gettime", now_us() - start, n, "call");

    if (pipe(there) || pipe(back)) { perror("pipe"); return 1; }
    pthread_t thread;
    pthread_create(&thread, NULL, echo, NULL);
    report("pipe round trip, 2 threads", ping(n), n, "round trip");
    char stop = 0;
    if (write(there[1], &stop, 1) != 1) return 1;
    pthread_join(thread, NULL);

    pid_t child = fork();
    if (child == 0) { echo(NULL); _exit(0); }
    report("pipe round trip, 2 processes", ping(n), n, "round trip");
    if (write(there[1], &stop, 1) != 1) return 1;
    waitpid(child, NULL, 0);

    long pages = 8192;
    char *memory = mmap(NULL, pages * 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (memory == MAP_FAILED) { perror("mmap"); return 1; }
    start = now_us();
    for (long i = 0; i < pages; ++i) memory[i * 4096] = 1;
    report("first touch of a page", now_us() - start, pages, "page");
    puts("CALLBENCH DONE");
    return 0;
}
