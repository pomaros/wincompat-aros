/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <stdio.h>
#include <stdint.h>
#include <signal.h>
#include <setjmp.h>
#include <time.h>
#define P 4096
#ifndef N
#define N 1030
#endif
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d\n", __LINE__); return 1; } } while (0)
static sigjmp_buf recovery;
static volatile sig_atomic_t expected;
static unsigned char pattern(unsigned page,unsigned offset)
{ return (unsigned char)((page * 37) ^ (page >> 8) ^ (offset * 19) ^ 3); }
static void fault(int sig) { if (expected) siglongjmp(recovery, 1); _exit(100 + sig); }
static int rejects_write(volatile unsigned char *p)
{
    expected = 1;
    if (!sigsetjmp(recovery, 1)) { *p = 99; expected = 0; return 0; }
    expected = 0; return 1;
}
static int check_pages(volatile unsigned char *p)
{
    for (int i = 0; i < N; ++i) {
        for (int j = 0; j < P; ++j) {
            if (i == 513 && !j) continue;
            CHECK(p[i * P + j] == pattern(i,j));
        }
    }
    CHECK(rejects_write(p));
    CHECK(rejects_write(p + 511 * P));
    CHECK(rejects_write(p + 512 * P));
    CHECK(rejects_write(p + 514 * P));
    CHECK(rejects_write(p + (N - 1) * P));
    return 0;
}
int main(void)
{
    volatile unsigned char *p = mmap(0, N * P, PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(p != MAP_FAILED);
    for (int i = 0; i < N; ++i)
        for (int j = 0; j < P; ++j) p[i * P + j] = pattern(i,j);
    CHECK(mprotect((void *)p, N * P, PROT_READ) == 0);
    CHECK(mprotect((void *)(p + 513 * P), P, PROT_READ | PROT_WRITE) == 0);
    p[513 * P] = 42;
    uint32_t *code = mmap(0, P, PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(code != MAP_FAILED);
    code[0] = 0x52800540; /* mov w0, #42 */
    code[1] = 0xd65f03c0; /* ret */
    __builtin___clear_cache((char *)code, (char *)code + 8);
    CHECK(mprotect(code, P, PROT_READ | PROT_EXEC) == 0);
    signal(SIGSEGV, fault);
    struct timespec before, after;
    clock_gettime(CLOCK_MONOTONIC, &before);
    pid_t child = fork(); CHECK(child >= 0);
    if (!child) {
        if (check_pages(p) || ((int (*)(void))code)() != 42 ||
            !rejects_write((void *)code) || p[513 * P] != 42) _exit(2);
        p[513 * P] = 77;
        _exit(p[513 * P] != 77);
    }
    int status;
    CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    clock_gettime(CLOCK_MONOTONIC, &after);
    CHECK(check_pages(p) == 0 && p[513 * P] == 42);
    CHECK(((int (*)(void))code)() == 42 && rejects_write((void *)code));
    CHECK(munmap((void *)p, N * P) == 0 && munmap(code, P) == 0);
    printf("FORK-PROTECTION PASS copied bytes, private writes, readonly runs, RX execution; fork/wait %.3f s\n",
        after.tv_sec - before.tv_sec + (after.tv_nsec - before.tv_nsec) / 1e9);
    return 0;
}
