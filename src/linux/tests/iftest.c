/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Interfaces as Linux programs list them: if_nameindex, getifaddrs and
 * SIOCGIFFLAGS through the Linux personality. Prints IFTEST PASS. */
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
int main(void)
{
    struct if_nameindex *ni = if_nameindex();
    if (!ni) { puts("IFTEST FAIL if_nameindex"); return 1; }
    for (struct if_nameindex *e = ni; e->if_index; ++e) printf("IFTEST index %u %s\n", e->if_index, e->if_name);
    if_freenameindex(ni);
    struct ifaddrs *ia;
    if (getifaddrs(&ia)) { puts("IFTEST FAIL getifaddrs"); return 1; }
    int v4 = 0;
    for (struct ifaddrs *e = ia; e; e = e->ifa_next)
        if (e->ifa_addr && e->ifa_addr->sa_family == AF_INET) {
            char a[32]; inet_ntop(AF_INET, &((struct sockaddr_in *)e->ifa_addr)->sin_addr, a, sizeof(a));
            printf("IFTEST addr %s %s flags %x\n", e->ifa_name, a, e->ifa_flags); ++v4;
        }
    freeifaddrs(ia);
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    struct ifreq r; memset(&r, 0, sizeof(r)); strcpy(r.ifr_name, "eth0");
    if (ioctl(s, SIOCGIFFLAGS, &r)) { puts("IFTEST FAIL SIOCGIFFLAGS"); return 1; }
    printf("IFTEST eth0 flags %x\n", r.ifr_flags);
    puts(v4 >= 2 ? "IFTEST PASS" : "IFTEST FAIL addresses");
    return 0;
}
