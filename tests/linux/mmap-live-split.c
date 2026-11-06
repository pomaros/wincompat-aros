/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <sys/mman.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <sched.h>
static atomic_int ready, stop;
static volatile uint64_t *first, *last;
static void *touch(void *unused)
{
    atomic_store(&ready, 1);
    while (!atomic_load(&stop)) { *first = 0x12345678; *last = 0x87654321; }
    return 0;
}
int main(void)
{
    size_t size = 8u << 20;
    char *p = mmap(0, size, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return 1;
    first = (void *)p; last = (void *)(p + size - 8);
    pthread_t t;
    if (pthread_create(&t, 0, touch, 0)) return 2;
    while (!atomic_load(&ready)) sched_yield();
    for (int i = 1; i <= 4; ++i)
        if (munmap(p + ((size_t)i << 20), 4096)) return 3;
    atomic_store(&stop, 1);
    if (pthread_join(t, 0) || *first != 0x12345678 || *last != 0x87654321) return 4;
    if (munmap(p, size)) return 5;
    puts("PASS concurrent access to retained pages during partial unmap");
    return 0;
}
