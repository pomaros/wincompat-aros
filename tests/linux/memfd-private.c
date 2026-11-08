/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <pthread.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

enum { P = 4096, N = 17 * P };
static int checks, failed;
#define CHECK(x) do { ++checks; if (!(x)) { ++failed; printf("FAIL line=%d %s\n", __LINE__, #x); } } while (0)
static pthread_barrier_t barrier;
static volatile unsigned char *concurrent;
static void *writer(void *arg)
{
    unsigned long i = (unsigned long)arg;
    pthread_barrier_wait(&barrier);
    concurrent[i] = 0x70 + i;
    return NULL;
}
int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    int fd = memfd_create("private-semantics", MFD_CLOEXEC);
    if (fd < 0 || ftruncate(fd, N)) return 2;
    unsigned char bytes[N]; memset(bytes, 0x41, sizeof(bytes));
    if (pwrite(fd, bytes, N, 0) != N) return 3;
    volatile unsigned char *s = mmap(NULL, N, 3, MAP_SHARED, fd, 0);
    volatile unsigned char *p = mmap(NULL, 3 * P, 3, MAP_PRIVATE, fd, 0);
    if (s == MAP_FAILED || p == MAP_FAILED) return 4;
    CHECK(s[0] == 0x41 && p[0] == 0x41);
    s[0] = 0x42; CHECK(p[0] == 0x42); /* still backed by the file */
    p[0] = 0x62;
    CHECK(s[0] == 0x42 && p[0] == 0x62);
    CHECK(pread(fd, bytes, 1, 0) == 1 && bytes[0] == 0x42);
    s[1] = 0x43; CHECK(p[1] == 0x41); /* whole private page detached */
    s[P] = 0x44; CHECK(p[P] == 0x44); /* untouched page still coherent */
    CHECK(mprotect((void *)(p + P), P, PROT_READ) == 0);
    CHECK(mprotect((void *)(p + P), P, 3) == 0);
    p[P] = 0x63; CHECK(s[P] == 0x44 && p[P] == 0x63);
    CHECK(mprotect((void *)(p + 2 * P), P, PROT_NONE) == 0);
    s[2 * P] = 0x45;
    CHECK(mprotect((void *)(p + 2 * P), P, 3) == 0);
    CHECK(p[2 * P] == 0x45);

    /* A controller copy must trigger COW too, without a guest store fault. */
    int pipefd[2]; if (pipe(pipefd)) return 5;
    unsigned char b = 0x66;
    CHECK(write(pipefd[1], &b, 1) == 1);
    CHECK(read(pipefd[0], (void *)(p + 2 * P), 1) == 1);
    CHECK(p[2 * P] == 0x66 && s[2 * P] == 0x45);
    close(pipefd[0]); close(pipefd[1]);

    /* Partial unmap must preserve both retained private pages. */
    CHECK(munmap((void *)(p + P), P) == 0);
    CHECK(p[0] == 0x62 && p[2 * P] == 0x66);

    /* Offset views straddle the memory file's 64 KiB backing chunks. */
    volatile unsigned char *q = mmap(NULL, 2 * P, PROT_NONE, MAP_PRIVATE, fd, 15 * P);
    if (q == MAP_FAILED) return 6;
    CHECK(mprotect((void *)q, 2 * P, 3) == 0);
    q[0] = 0x51; q[P] = 0x52;
    CHECK(s[15 * P] == 0x41 && s[16 * P] == 0x41);

    /* Dirty private pages copy on fork; untouched views retain their file. */
    volatile unsigned char *clean = mmap(NULL, P, 3, MAP_PRIVATE, fd, 4 * P);
    if (clean == MAP_FAILED) return 7;
    pid_t child = fork();
    if (!child) {
        int ok = p[0] == 0x62 && clean[0] == 0x41;
        p[0] = 0x77; clean[0] = 0x78;
        _exit(ok && s[0] == 0x42 && s[4 * P] == 0x41 ? 0 : 8);
    }
    int status = -1;
    CHECK(child > 0 && waitpid(child, &status, 0) == child && status == 0);
    CHECK(p[0] == 0x62 && clean[0] == 0x41 && s[4 * P] == 0x41);

    concurrent = mmap(NULL, P, 3, MAP_PRIVATE, fd, 5 * P);
    if (concurrent == MAP_FAILED) return 9;
    pthread_t threads[4];
    if (pthread_barrier_init(&barrier, NULL, 4)) return 10;
    for (unsigned long i = 0; i < 4; ++i)
        if (pthread_create(&threads[i], NULL, writer, (void *)i)) return 11;
    for (int i = 0; i < 4; ++i) CHECK(pthread_join(threads[i], NULL) == 0);
    for (int i = 0; i < 4; ++i) CHECK(concurrent[i] == 0x70 + i && s[5 * P + i] == 0x41);
    pthread_barrier_destroy(&barrier);
    CHECK(munmap((void *)concurrent, P) == 0);
    CHECK(munmap((void *)clean, P) == 0);
    CHECK(munmap((void *)q, 2 * P) == 0);
    CHECK(munmap((void *)p, 3 * P) == 0);
    CHECK(munmap((void *)s, N) == 0);
    CHECK(close(fd) == 0);
    printf("MEMFD_PRIVATE checks=%d failed=%d %s\n", checks, failed, failed ? "FAIL" : "PASS");
    return !!failed;
}
