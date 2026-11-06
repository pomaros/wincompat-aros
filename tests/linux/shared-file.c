/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

/* Exercise disk -> mapping -> disk, including a read-only view on an
 * O_RDWR descriptor. Run under LinuxHost with a disposable file path. */
int main(int argc, char **argv)
{
    unsigned char expected[4096], got[4096];
    if (argc != 2) return 2;
    for (int mode = 0; mode < 2; ++mode) {
        for (unsigned i = 0; i < sizeof(expected); ++i)
            expected[i] = (unsigned char)(i * 37 + 19);
        int fd = open(argv[1], O_RDWR | O_CREAT | O_TRUNC, 0600);
        if (fd < 0 || write(fd, expected, sizeof(expected)) != sizeof(expected)) return 3;
        unsigned char *p = mmap(NULL, sizeof(expected), PROT_READ | (mode ? PROT_WRITE : 0), MAP_SHARED, fd, 0);
        if (p == MAP_FAILED) return 4;
        if (memcmp(p, expected, sizeof(expected))) {
            printf("SHARED-FILE FAIL initial mode=%d first=%u expected=%u\n", mode, p[0], expected[0]);
            return 5;
        }
        if (mode) { p[31] = 0xa7; expected[31] = 0xa7; }
        if (msync(p, sizeof(expected), MS_SYNC) || munmap(p, sizeof(expected))) return 6;
        close(fd);
        fd = open(argv[1], O_RDONLY);
        if (fd < 0 || read(fd, got, sizeof(got)) != sizeof(got) || memcmp(got, expected, sizeof(got))) return 7;
        close(fd);
    }
    unlink(argv[1]);
    puts("SHARED-FILE PASS readonly/readwrite initialization and persistence");
    return 0;
}
