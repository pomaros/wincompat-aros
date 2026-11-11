/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <sys/mman.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>

enum { P = 4096, COUNT = 9 };
int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    int fd = memfd_create("overlay", MFD_CLOEXEC), failed = 0;
    if (fd < 0 || ftruncate(fd, P)) return 2;
    unsigned char file[P]; memset(file, 0x5a, P);
    if (pwrite(fd, file, P, 0) != P) return 3;
    for (int prot = 0; prot <= 3; ++prot) {
        unsigned char *p = mmap(NULL, COUNT * P, 3, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (p == MAP_FAILED) return 4;
        for (int i = 0; i < COUNT * P; ++i) p[i] = (unsigned char)(i * 13 + i / P + 17);
        if (mprotect(p, COUNT * P, prot)) return 5;
        void *q = mmap(p + 4 * P, P, PROT_READ, MAP_SHARED | MAP_FIXED, fd, 0);
        if (q != p + 4 * P) return 6;
        if (mprotect(p, 4 * P, 3) || mprotect(p + 5 * P, 4 * P, 3)) return 7;
        int bad = 0;
        for (int i = 0; i < COUNT * P; ++i) {
            unsigned char expected = i / P == 4 ? 0x5a : (unsigned char)(i * 13 + i / P + 17);
            if (p[i] != expected) ++bad;
        }
        printf("ANON_OVERLAY prot=%d mismatch_bytes=%d\n", prot, bad);
        failed += bad != 0;
        if (munmap(p, COUNT * P)) return 8;
    }
    if (close(fd)) return 9;
    printf("ANON_OVERLAY cases=4 failed=%d\n", failed);
    return failed ? 1 : 0;
}
