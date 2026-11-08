/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <setjmp.h>
#define P 4096u
#define SIZE (32u << 20)
#define CHECK(c) do { if (!(c)) { printf("ANON_DEMAND FAIL line=%d errno=%d\n", __LINE__, errno); return 1; } } while (0)
static sigjmp_buf recovery;
static volatile sig_atomic_t expecting;
static void fault(int sig) { if (expecting) siglongjmp(recovery, 1); _exit(100 + sig); }
int main(int argc, char **argv)
{
    int populate = argc > 1 && !strcmp(argv[1], "--populate");
    volatile unsigned char *p = mmap(NULL, SIZE, PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS | (populate ? MAP_POPULATE : 0), -1, 0);
    CHECK(p != MAP_FAILED);
    printf("ANON_DEMAND RESERVED populate=%d bytes=%u address=%p\n", populate, SIZE, (void *)p);
    fflush(stdout);
    sleep(8); /* Independent debugger samples residency before any payload access. */
    CHECK(p[0] == 0 && p[511*P] == 0 && p[512*P] == 0 && p[SIZE-1] == 0);
    p[0] = 31; p[SIZE-1] = 71;
    CHECK(mprotect((void *)(p + 511*P), 3*P, PROT_READ) == 0);
    CHECK(p[513*P] == 0);
    signal(SIGSEGV, fault); expecting = 1;
    if (!sigsetjmp(recovery, 1)) { p[512*P] = 99; CHECK(0); }
    expecting = 0;
    CHECK(mprotect((void *)(p + 512*P), P, PROT_READ | PROT_WRITE) == 0);
    p[512*P] = 42;
    /* Empty pathname comes from an untouched readable page: ENOENT, not EFAULT. */
    CHECK(open((const char *)(p + 1000*P), O_RDONLY) == -1 && errno == ENOENT);
    int fds[2]; CHECK(pipe(fds) == 0);
    uint64_t marker = UINT64_C(0x1234567890abcdef), got = 0;
    CHECK(write(fds[1], &marker, sizeof(marker)) == sizeof(marker));
    CHECK(read(fds[0], (void *)(p + 1200*P), sizeof(marker)) == sizeof(marker));
    memcpy(&got, (const void *)(p + 1200*P), sizeof(got)); CHECK(got == marker);
    /* Controller read of an untouched anonymous page returns zero bytes. */
    CHECK(write(fds[1], (const void *)(p + 1400*P), sizeof(got)) == sizeof(got));
    CHECK(read(fds[0], &got, sizeof(got)) == sizeof(got) && got == 0);
    close(fds[0]); close(fds[1]);
    pid_t child = fork(); CHECK(child >= 0);
    if (!child) {
        if (p[0] != 31 || p[512*P] != 42 || p[SIZE-1] != 71 || p[2000*P] != 0) _exit(2);
        p[0] = 88; p[2000*P] = 91;
        _exit(p[2000*P] != 91);
    }
    int status; CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK(p[0] == 31 && p[2000*P] == 0 && p[SIZE-1] == 71);
    CHECK(munmap((void *)(p + P), 2*P) == 0);
    CHECK(p[0] == 31 && p[SIZE-1] == 71);
    CHECK(munmap((void *)p, SIZE) == 0);
    printf("ANON_DEMAND PASS populate=%d zero, protection, controller copies, fork isolation, partial unmap\n", populate);
    return 0;
}
