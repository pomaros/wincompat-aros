/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

/* Start before AROSTCP, then start the stack when OFFLINE is printed. */
int main(void)
{
    int offline = 0;
    for (int attempt = 0; attempt < 60; ++attempt) {
        int fd = socket(AF_INET, SOCK_STREAM, 0);
        if (fd >= 0) {
            struct sockaddr_in addr = {
                .sin_family = AF_INET,
                .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
            };
            int bound = bind(fd, (struct sockaddr *)&addr, sizeof(addr));
            int closed = close(fd);
            if (bound || closed || !offline) return 1;
            puts("LATE_SOCKET PASS");
            return 0;
        }
        if (errno != EAFNOSUPPORT) {
            perror("socket");
            return 1;
        }
        if (!offline) {
            puts("OFFLINE");
            fflush(stdout);
            offline = 1;
        }
        sleep(1);
    }
    return 1;
}
