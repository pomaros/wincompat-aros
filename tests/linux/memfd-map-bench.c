/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Separate memory-file mapping setup from allocation, faults and teardown. */
#define _GNU_SOURCE
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>

static uint64_t micros(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) exit(20);
    return (uint64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}
int main(int argc, char **argv)
{
    unsigned count = 4096, peers = 0;
    if (argc > 3) return 2;
    if (argc >= 2) {
        char *end; unsigned long n = strtoul(argv[1], &end, 10);
        if (*end || n > 8192) return 2;
        count = n;
    }
    if (argc == 3) {
        char *end; unsigned long n = strtoul(argv[2], &end, 10);
        if (*end || n > 16) return 2;
        peers = n;
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    int ready[2], gate[2]; pid_t children[16];
    if (pipe(ready) || pipe(gate)) return 10;
    for (unsigned i = 0; i < peers; ++i) {
        children[i] = fork();
        if (children[i] < 0) return 11;
        if (!children[i]) {
            char token = 1;
            close(ready[0]); close(gate[1]);
            if (write(ready[1], &token, 1) != 1) _exit(12);
            close(ready[1]);
            _exit(read(gate[0], &token, 1) == 0 ? 0 : 13);
        }
    }
    close(ready[1]); close(gate[0]);
    for (unsigned i = 0; i < peers; ++i) {
        char token;
        if (read(ready[0], &token, 1) != 1) return 14;
    }
    close(ready[0]);
    printf("MAP_BENCH parked_peers=%u\n", peers);
    void **holes = calloc(count ? count : 1, sizeof(*holes));
    if (!holes) return 3;
    uint64_t start = micros();
    for (unsigned i = 0; i < count; ++i) {
        holes[i] = mmap(NULL, 4096, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (holes[i] == MAP_FAILED) return 4;
    }
    printf("MAP_BENCH reservations=%u setup_us=%llu\n", count, (unsigned long long)(micros()-start));
    const size_t bytes = 4 * 1024 * 1024;
    int fd = memfd_create("map-bench", MFD_CLOEXEC);
    unsigned char marker = 0x5a;
    if (fd < 0 || ftruncate(fd, bytes) || pwrite(fd, &marker, 1, bytes-1) != 1) return 5;
    for (unsigned round = 0; round < 3; ++round) {
        start = micros();
        volatile unsigned char *view = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0);
        uint64_t mapped = micros();
        if (view == MAP_FAILED || view[bytes-1] != marker) return 6;
        if (munmap((void *)view, bytes)) return 7;
        printf("MAP_BENCH round=%u pages=%zu map_us=%llu unmap_us=%llu\n", round, bytes/4096,
               (unsigned long long)(mapped-start), (unsigned long long)(micros()-mapped));
    }
    if (close(fd)) return 8;
    for (unsigned round = 0; round < 3; ++round) {
        start = micros();
        volatile unsigned char *view = mmap(NULL, bytes, PROT_READ | PROT_WRITE,
                                            MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (view == MAP_FAILED) return 16;
        for (size_t i = 0; i < bytes; i += 4096) view[i] = 0xa5;
        uint64_t touched = micros();
        if (mprotect((void *)view, bytes, PROT_READ | PROT_EXEC)) return 19;
        uint64_t executable = micros();
        if (mprotect((void *)view, bytes, PROT_READ | PROT_WRITE)) return 21;
        uint64_t writable = micros();
        for (size_t i = 0; i < bytes; i += 4096) if (view[i] != 0xa5) return 17;
        if (munmap((void *)view, bytes)) return 18;
        printf("ALLOC_BENCH round=%u pages=%zu touch_us=%llu unmap_us=%llu\n", round, bytes/4096,
               (unsigned long long)(touched-start), (unsigned long long)(micros()-writable));
        printf("PROTECT_BENCH round=%u rx_us=%llu rw_us=%llu\n", round,
               (unsigned long long)(executable-touched), (unsigned long long)(writable-executable));
    }
    for (unsigned i = 0; i < count; ++i) if (munmap(holes[i], 4096)) return 9;
    free(holes);
    close(gate[1]);
    for (unsigned i = 0; i < peers; ++i) {
        int status;
        if (waitpid(children[i], &status, 0) != children[i] || !WIFEXITED(status) || WEXITSTATUS(status)) return 15;
    }
    puts("MAP_BENCH PASS");
    return 0;
}
