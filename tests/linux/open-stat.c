/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <sys/stat.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

#define CHECK(x) do { if (!(x)) { printf("OPEN_STAT FAIL line=%d errno=%d\n", __LINE__, errno); return 1; } } while (0)
static uint64_t usec(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) return 0;
    return (uint64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}
int main(int argc, char **argv)
{
    CHECK(argc == 2);
    CHECK(mkdir(argv[1], 0700) == 0);
    char a[512], b[512];
    CHECK(snprintf(a, sizeof(a), "%s/a", argv[1]) < (int)sizeof(a));
    CHECK(snprintf(b, sizeof(b), "%s/b", argv[1]) < (int)sizeof(b));
    int first = open(a, O_CREAT | O_EXCL | O_RDWR, 0600);
    CHECK(first >= 0 && write(first, "old", 3) == 3);
    struct stat old, current, byfd;
    CHECK(fstat(first, &old) == 0 && old.st_size == 3);
    uint64_t start = usec();
    CHECK(start != 0);
    for (unsigned i = 0; i < 512; ++i) {
        CHECK(stat(a, &current) == 0);
        CHECK(current.st_ino == old.st_ino && current.st_size == 3);
    }
    uint64_t end = usec();
    CHECK(end >= start);
    printf("OPEN_STAT_BENCH held=1 calls=512 elapsed_us=%llu\n", (unsigned long long)(end - start));
    CHECK(ftruncate(first, 4096) == 0 && stat(a, &current) == 0 && current.st_size == 4096);
    unsigned char *view = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, first, 0);
    CHECK(view != MAP_FAILED);
    CHECK(rename(a, b) == 0 && stat(b, &current) == 0 && current.st_ino == old.st_ino);
    CHECK(stat(a, &current) == -1 && errno == ENOENT);
    int replacement = open(a, O_CREAT | O_EXCL | O_RDWR, 0600);
    CHECK(replacement >= 0 && write(replacement, "newer", 5) == 5);
    CHECK(fstat(replacement, &byfd) == 0 && byfd.st_ino != old.st_ino);
    CHECK(rename(a, b) == 0 && stat(b, &current) == 0);
    CHECK(current.st_ino == byfd.st_ino && current.st_size == 5);
    CHECK(fstat(first, &current) == 0 && current.st_ino == old.st_ino && current.st_size == 4096 && current.st_nlink == 0);
    view[1] = 'Z';
    CHECK(msync(view, 4096, MS_SYNC) == 0);
    char bytes[5];
    CHECK(pread(first, bytes, 3, 0) == 3 && bytes[0] == 'o' && bytes[1] == 'Z' && bytes[2] == 'd');
    CHECK(pread(replacement, bytes, 5, 0) == 5 && bytes[0] == 'n' && bytes[1] == 'e' && bytes[4] == 'r');
    CHECK(stat(b, &current) == 0 && current.st_size == 5 && current.st_ino == byfd.st_ino);
    CHECK(munmap(view, 4096) == 0);
    CHECK(close(first) == 0 && close(replacement) == 0);
    CHECK(stat(b, &current) == 0 && current.st_ino == byfd.st_ino && current.st_size == 5);
    CHECK(unlink(b) == 0 && stat(b, &current) == -1 && errno == ENOENT);
    CHECK(rmdir(argv[1]) == 0);
    puts("OPEN_STAT PASS held size, truncate, rename, replacement, detached mapping isolation, closed file, cleanup");
    return 0;
}
