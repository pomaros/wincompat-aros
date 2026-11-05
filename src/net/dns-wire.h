/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef POM_DNS_WIRE_H
#define POM_DNS_WIRE_H
#include <stddef.h>
#include <stdint.h>
#define POM_DNS_ADDR_LIMIT 16
struct pom_dns_ipv4 {uint32_t count;unsigned char addresses[POM_DNS_ADDR_LIMIT][4];char canonical[256];};
struct pom_dns_hints {uint32_t flags,family,socktype,protocol;};
/* Build numeric Windows pointer layouts for an owned guest destination.
 * Source is a normalized copied resolver result, never native netdb pointers.
 * 32/64-bit layouts have independent bounds. Short buffers report required
 * bytes with error122; every failure preserves output bytes. Not DNS or IO. */
uint32_t pom_dns_addrinfo(unsigned bits,uint64_t guest_base,const struct pom_dns_hints *,uint16_t port,
    const struct pom_dns_ipv4 *,void *out,size_t capacity,size_t *needed);
uint32_t pom_dns_hostent(unsigned bits,uint64_t guest_base,const struct pom_dns_ipv4 *,
    void *out,size_t capacity,size_t *needed);
#endif
