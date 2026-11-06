/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * AF_INET through the Linux personality: resolve a name with musl's DNS
 * (UDP), connect over TCP with a poll-driven non-blocking connect, send an
 * HTTP request and print the status line. Prints NETTEST PASS. */
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>

int main(int argc, char **argv)
{
    const char *host = argc > 1 ? argv[1] : "example.com";
    struct addrinfo hints = {0}, *res;
    hints.ai_family = AF_INET; hints.ai_socktype = SOCK_STREAM;
    int rc = getaddrinfo(host, "80", &hints, &res);
    if (rc) { printf("NETTEST FAIL getaddrinfo %s: %s\n", host, gai_strerror(rc)); return 1; }
    char ip[32];
    inet_ntop(AF_INET, &((struct sockaddr_in *)res->ai_addr)->sin_addr, ip, sizeof(ip));
    printf("NETTEST %s is %s\n", host, ip);
    int s = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
    if (s < 0) { printf("NETTEST FAIL socket %d\n", errno); return 1; }
    if (connect(s, res->ai_addr, res->ai_addrlen) && errno != EINPROGRESS) { printf("NETTEST FAIL connect %d\n", errno); return 1; }
    struct pollfd pf = {s, POLLOUT, 0};
    if (poll(&pf, 1, 10000) != 1) { printf("NETTEST FAIL connect timeout\n"); return 1; }
    int err = 0; socklen_t el = sizeof(err);
    getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &el);
    if (err) { printf("NETTEST FAIL connect error %d\n", err); return 1; }
    fcntl(s, F_SETFL, 0);
    char req[256];
    snprintf(req, sizeof(req), "GET / HTTP/1.0\r\nHost: %s\r\n\r\n", host);
    if (send(s, req, strlen(req), 0) != (ssize_t)strlen(req)) { printf("NETTEST FAIL send %d\n", errno); return 1; }
    char buf[512];
    ssize_t n = recv(s, buf, sizeof(buf) - 1, 0);
    if (n <= 0) { printf("NETTEST FAIL recv %zd %d\n", n, errno); return 1; }
    buf[n] = 0;
    char *eol = strchr(buf, '\r'); if (eol) *eol = 0;
    printf("NETTEST reply: %s\n", buf);
    close(s);
    puts("NETTEST PASS");
    return 0;
}
