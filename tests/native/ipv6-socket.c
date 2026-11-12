/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <exec/types.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/bsdsocket.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>

struct Library *SocketBase;
static BPTR output;

static void report(const char *operation, LONG result)
{
    char line[160];
    int length = snprintf(line, sizeof(line),
                          "IPV6_PROBE %s result=%ld errno=%ld\n", operation,
                          (long)result, result < 0 ? (long)Errno() : 0L);
    if (length > 0) Write(output, line, length);
}

int main(void)
{
    LONG stream = -1, datagram = -1;
    int failed = 0;

    output = Open((CONST_STRPTR)"VMWORK0:ipv6-native-probe.log", MODE_NEWFILE);
    if (!output) return 21;
    SocketBase = OpenLibrary((CONST_STRPTR)"bsdsocket.library", 0);
    if (!SocketBase) {
        Write(output, "IPV6_PROBE open_library FAILED\n", 31);
        Close(output);
        return 20;
    }
    report("open_library_version", SocketBase->lib_Version);

    stream = socket(AF_INET6, SOCK_STREAM, 0);
    report("socket_stream", stream);
    if (stream < 0) failed = 1;

    datagram = socket(AF_INET6, SOCK_DGRAM, 0);
    report("socket_datagram", datagram);
    if (datagram < 0) failed = 1;

    if (stream >= 0) {
        LONG one = 1;
        LONG result = setsockopt(stream, IPPROTO_IPV6, IPV6_V6ONLY,
                                 &one, sizeof(one));
        report("set_v6only", result);
        if (result < 0) failed = 1;

        struct sockaddr_in6 address;
        memset(&address, 0, sizeof(address));
        address.sin6_len = sizeof(address);
        address.sin6_family = AF_INET6;
        address.sin6_addr.s6_addr[15] = 1;
        result = bind(stream, (struct sockaddr *)&address, sizeof(address));
        report("bind_loopback", result);
        if (result < 0) failed = 1;
    }

    if (datagram >= 0) CloseSocket(datagram);
    if (stream >= 0) CloseSocket(stream);
    CloseLibrary(SocketBase);
    SocketBase = NULL;
    if (failed) Write(output, "IPV6_PROBE FAILED\n", 18);
    else Write(output, "IPV6_PROBE PASS\n", 16);
    Close(output);
    return failed ? 10 : 0;
}
