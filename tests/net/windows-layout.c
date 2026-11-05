/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <stddef.h>
_Static_assert(sizeof(struct sockaddr_in)==16,"IPv4 socket ABI");
_Static_assert(AF_INET==2 && SOCK_STREAM==1 && SOCK_DGRAM==2,"protocol enums");
_Static_assert(AI_PASSIVE==1 && AI_CANONNAME==2 && AI_NUMERICHOST==4 && AI_NUMERICSERV==8 && AI_ADDRCONFIG==0x400,"supported flags");
#if defined(__i386__)
_Static_assert(sizeof(ADDRINFOA)==32 && offsetof(ADDRINFOA,ai_addrlen)==16,"addrinfo32 size");
_Static_assert(offsetof(ADDRINFOA,ai_canonname)==20 && offsetof(ADDRINFOA,ai_addr)==24 && offsetof(ADDRINFOA,ai_next)==28,"addrinfo32 pointers");
_Static_assert(sizeof(struct hostent)==16 && offsetof(struct hostent,h_addrtype)==8 && offsetof(struct hostent,h_addr_list)==12,"hostent32");
#elif defined(__aarch64__)
_Static_assert(sizeof(ADDRINFOA)==48 && offsetof(ADDRINFOA,ai_addrlen)==16,"addrinfo64 size");
_Static_assert(offsetof(ADDRINFOA,ai_canonname)==24 && offsetof(ADDRINFOA,ai_addr)==32 && offsetof(ADDRINFOA,ai_next)==40,"addrinfo64 pointers");
_Static_assert(sizeof(struct hostent)==32 && offsetof(struct hostent,h_addrtype)==16 && offsetof(struct hostent,h_addr_list)==24,"hostent64");
#else
#error Select Windows x86 or ARM64 layout
#endif
