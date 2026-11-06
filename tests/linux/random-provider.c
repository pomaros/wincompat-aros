/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <sys/random.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { printf("RANDOM FAIL line %d errno %d\n", __LINE__, errno); return 1; } } while (0)
int main(void)
{
    unsigned char a[64], b[64], zero[64] = {0};
    CHECK(getrandom(NULL, 0, 0) == 0);
    CHECK(getrandom(a, sizeof(a), 0x80000000u) == -1 && errno == EINVAL);
    CHECK(getrandom(a, sizeof(a), 0) == sizeof(a));
    CHECK(memcmp(a, zero, sizeof(a)));
    int fd = open("/dev/urandom", O_RDONLY); CHECK(fd >= 0);
    CHECK(read(fd, b, sizeof(b)) == sizeof(b) && memcmp(a, b, sizeof(a)));
    CHECK(close(fd) == 0);
    fd = open("/dev/random", O_RDONLY); CHECK(fd >= 0);
    CHECK(read(fd, b, sizeof(b)) == sizeof(b) && memcmp(a, b, sizeof(a)));
    CHECK(close(fd) == 0);
    void *ro = mmap(0, 4096, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(ro != MAP_FAILED);
    CHECK(getrandom(ro, 16, GRND_NONBLOCK) == -1 && errno == EFAULT);
    CHECK(munmap(ro, 4096) == 0);
    int fds[2]; CHECK(pipe(fds) == 0);
    pid_t child = fork(); CHECK(child >= 0);
    if (!child) {
        close(fds[0]);
        int ok = getrandom(b, sizeof(b), GRND_RANDOM) == sizeof(b) && write(fds[1], b, sizeof(b)) == sizeof(b);
        _exit(!ok);
    }
    close(fds[1]);
    CHECK(getrandom(a, sizeof(a), GRND_NONBLOCK) == sizeof(a));
    CHECK(read(fds[0], b, sizeof(b)) == sizeof(b) && memcmp(a, b, sizeof(a)));
    close(fds[0]); int status;
    CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    puts("RANDOM PASS syscall, devices, flags, readonly refusal, fork; provider quality requires separate evidence");
    return 0;
}
