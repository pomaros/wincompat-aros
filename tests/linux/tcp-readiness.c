/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <arpa/inet.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(atoi(argv[2]))};
    if (inet_pton(AF_INET, argv[1], &a.sin_addr) != 1) return 2;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0 || connect(fd, (void *)&a, sizeof(a))) return 3;
    double start = now();
    size_t total = 0;
    unsigned char b[65536];
    for (;;) {
        struct pollfd p = {fd, POLLIN, 0};
        if (poll(&p, 1, 1000) <= 0) return 4;
        ssize_t n = recv(fd, b, sizeof(b), 0);
        if (n < 0) return 5;
        if (!n) break;
        for (ssize_t i = 0; i < n; ++i)
            if (b[i] != (unsigned char)((total + i) * 37 + 19)) return 6;
        total += n;
        if (now() - start > 10) {
            printf("TCP readiness stalled bytes=%zu seconds=%.6f FAIL\n", total, now() - start);
            return 7;
        }
    }
    close(fd);
    int ok = total == 1048576 && now() - start < 10;
    printf("TCP readiness bytes=%zu seconds=%.6f %s\n", total, now() - start, ok ? "PASS" : "FAIL");
    return !ok;
}
