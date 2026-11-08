/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <sys/mman.h>
#include <signal.h>
#include <ucontext.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static volatile sig_atomic_t bus, segv, armed;
static void fault(int sig, siginfo_t *info, void *context)
{
    (void)info;
    if (!armed) _exit(100 + sig);
    if (sig == SIGBUS) ++bus; else ++segv;
    ((ucontext_t *)context)->uc_mcontext.pc += 4;
}
static void pair_store(void *p)
{
    __asm__ volatile("movi v0.16b, #0x5a\n\tmovi v1.16b, #0xa5\n\tstp q0, q1, [%0]"
                     :: "r"(p) : "v0", "v1", "memory");
}
#define CHECK(x) do { if (!(x)) { printf("RESERVED_ALIGNMENT FAIL line=%d bus=%d segv=%d\n", __LINE__, bus, segv); return 1; } } while (0)
int main(int argc, char **argv)
{
    int expected = argc == 2 ? atoi(argv[1]) : 0;
    struct sigaction action = {.sa_sigaction = fault, .sa_flags = SA_SIGINFO};
    sigemptyset(&action.sa_mask);
    CHECK(!sigaction(SIGBUS, &action, NULL) && !sigaction(SIGSEGV, &action, NULL));
    unsigned char *p = mmap((void *)0x082df000, 4096, PROT_READ | PROT_WRITE,
        MAP_FIXED_NOREPLACE | MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(p == (void *)0x082df000);
    armed = 1;
    pair_store(p + 0xd24); /* First touch: unaligned, within one reserved page. */
    CHECK(bus == expected && !segv);
    p[0] = 1; /* Aligned byte touch commits the reference's remaining reservation. */
    pair_store(p + 0xd24);
    CHECK(bus == expected && !segv);
    for (int i = 0; i < 32; ++i) CHECK(p[0xd24+i] == (i < 16 ? 0x5a : 0xa5));
    /* A resident exclusive load really requires alignment: keep SIGBUS. */
    uint64_t first, second;
    __asm__ volatile("ldxp %0, %1, [%2]\n\tclrex" : "=&r"(first), "=&r"(second) : "r"(p + 4) : "memory");
    CHECK(bus == expected + 1 && !segv);
    CHECK(!mprotect(p, 4096, PROT_READ));
    pair_store(p + 0xd24);
    CHECK(bus == expected + 1 && segv == 1);
    CHECK(!munmap(p, 4096));
    /* An unowned address must remain inaccessible, regardless of abort order. */
    pair_store((void *)0x08010004);
    CHECK(bus + segv == expected + 3);
    armed = 0;
    printf("RESERVED_ALIGNMENT PASS first_touch_bus=%d resident_alignment=BUS readonly=SEGV unowned=denied\n", expected);
    return 0;
}
