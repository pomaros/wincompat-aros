/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

static int fail(const char *operation)
{
    fprintf(stderr, "IPV6_LOOPBACK FAIL %s errno=%d\n", operation, errno);
    return 1;
}

int main(void)
{
    int receiver = socket(AF_INET6, SOCK_DGRAM, 0);
    if (receiver < 0) return fail("socket_receiver");
    int one = 1;
    if (setsockopt(receiver, IPPROTO_IPV6, IPV6_V6ONLY, &one, sizeof(one)))
        return fail("setsockopt_v6only");
    int value = 0;
    socklen_t value_length = sizeof(value);
    if (getsockopt(receiver, IPPROTO_IPV6, IPV6_V6ONLY, &value,
                   &value_length) || value_length != sizeof(value) || value != 1)
        return fail("getsockopt_v6only");

    struct sockaddr_in6 address;
    memset(&address, 0, sizeof(address));
    address.sin6_family = AF_INET6;
    address.sin6_addr = in6addr_loopback;
    if (bind(receiver, (struct sockaddr *)&address, sizeof(address)))
        return fail("bind_receiver");
    socklen_t length = sizeof(address);
    if (getsockname(receiver, (struct sockaddr *)&address, &length) ||
        length != sizeof(address) || address.sin6_family != AF_INET6 ||
        !address.sin6_port)
        return fail("getsockname_receiver");

    int sender = socket(AF_INET6, SOCK_DGRAM, 0);
    if (sender < 0) return fail("socket_sender");
    const char payload[] = "ipv6";
    if (sendto(sender, payload, sizeof(payload), 0,
               (struct sockaddr *)&address, sizeof(address)) != sizeof(payload))
        return fail("sendto_loopback");

    struct pollfd ready = {receiver, POLLIN, 0};
    if (poll(&ready, 1, 2000) != 1 || !(ready.revents & POLLIN))
        return fail("poll_receiver");
    char received[16] = {0};
    struct sockaddr_in6 peer;
    length = sizeof(peer);
    if (recvfrom(receiver, received, sizeof(received), 0,
                 (struct sockaddr *)&peer, &length) != sizeof(payload) ||
        length != sizeof(peer) || peer.sin6_family != AF_INET6 ||
        memcmp(received, payload, sizeof(payload)))
        return fail("recvfrom_loopback");

    close(sender);
    close(receiver);

    int listener = socket(AF_INET6, SOCK_STREAM, 0);
    if (listener < 0) return fail("socket_listener");
    if (setsockopt(listener, IPPROTO_IPV6, IPV6_V6ONLY, &one, sizeof(one)))
        return fail("setsockopt_listener");
    memset(&address, 0, sizeof(address));
    address.sin6_family = AF_INET6;
    address.sin6_addr = in6addr_loopback;
    if (bind(listener, (struct sockaddr *)&address, sizeof(address)) ||
        listen(listener, 1))
        return fail("listen_loopback");
    length = sizeof(address);
    if (getsockname(listener, (struct sockaddr *)&address, &length))
        return fail("getsockname_listener");
    int client = socket(AF_INET6, SOCK_STREAM, 0);
    if (client < 0 || connect(client, (struct sockaddr *)&address,
                              sizeof(address)))
        return fail("connect_loopback");
    struct sockaddr_in6 accepted_address;
    length = sizeof(accepted_address);
    int accepted = accept(listener, (struct sockaddr *)&accepted_address, &length);
    if (accepted < 0 || length != sizeof(accepted_address) ||
        accepted_address.sin6_family != AF_INET6)
        return fail("accept_loopback");
    if (send(client, payload, sizeof(payload), 0) != sizeof(payload) ||
        recv(accepted, received, sizeof(received), 0) != sizeof(payload) ||
        memcmp(received, payload, sizeof(payload)))
        return fail("tcp_transfer");
    close(accepted);
    close(client);
    close(listener);
    puts("IPV6_LOOPBACK PASS socket option bind name UDP TCP accept");
    return 0;
}
