/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <setjmp.h>
static sigjmp_buf recovery;
static volatile sig_atomic_t expect_fault;
static void fault(int sig) { if (expect_fault) siglongjmp(recovery, 1); _exit(100 + sig); }
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d errno %d\n", __LINE__, errno); return 1; } } while (0)
int main(int argc, char **argv)
{
    CHECK(argc == 2);
    const size_t size = 80u << 20, total = 96u << 20;
    int fd = open(argv[1], O_CREAT | O_TRUNC | O_RDWR, 0600);
    CHECK(fd >= 0 && ftruncate(fd, size) == 0);
    uint64_t marker = UINT64_C(0x1020304050607080), got = 0;
    CHECK(pwrite(fd, &marker, sizeof(marker), size - sizeof(marker)) == sizeof(marker));
    char *p = mmap((void *)0x6cb80000, total, PROT_NONE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    CHECK(p == (void *)0x6cb80000);
    CHECK(mprotect(p, size, PROT_READ | PROT_WRITE) == 0);
    /* CPU demand fault on a low-address block before any controller copy. */
    p[0] = 1;
    p[4096] = 2;
    p[size - 1] = 1;
    CHECK(pread(fd, p, size, 0) == (ssize_t)size);
    memcpy(&got, p + size - sizeof(got), sizeof(got));
    CHECK(got == marker && p[0] == 0 && p[16u << 20] == 0);
    CHECK(pread(fd, p + size, 8, 0) == -1 && errno == EFAULT);
    CHECK(mprotect(p, size, PROT_READ) == 0);
    CHECK(pread(fd, p, 8, 0) == -1 && errno == EFAULT);
    signal(SIGSEGV, fault); expect_fault = 1;
    if (!sigsetjmp(recovery, 1)) { *(volatile char *)p = 1; CHECK(0); }
    expect_fault = 0;
    CHECK(mprotect(p, size, PROT_READ | PROT_WRITE) == 0);
    p[0] = 7; CHECK(p[0] == 7);
    CHECK(munmap(p, total) == 0);
    close(fd); unlink(argv[1]);
    puts("PASS low lazy fault, full large pread, zero fill and access protection");
    return 0;
}
