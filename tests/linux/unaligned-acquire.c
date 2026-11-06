/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <ucontext.h>
static volatile sig_atomic_t faults;
static void caught(int s, siginfo_t *i, void *v)
{
    (void)s;
    (void)i;
    ++faults;
    ((ucontext_t *)v)->uc_mcontext.pc += 4;
}

int main(void)
{
    uint64_t mmfr2;
    __asm__ volatile("mrs %0, ID_AA64MMFR2_EL1" : "=r"(mmfr2));
    if (((mmfr2 >> 32) & 15) != 1) {
        puts("Unaligned acquire/release: LSE2 absent SKIP");
        return 0;
    }
    _Alignas(64) unsigned char b[128];
    for (int i = 0; i < 128; ++i) b[i] = i;
    struct sigaction a = {.sa_sigaction = caught, .sa_flags = SA_SIGINFO};
    if (sigaction(SIGBUS, &a, 0) || sigaction(SIGSEGV, &a, 0)) return 2;

    uint64_t v = 0;
    void *p = b + 15;
    __asm__ volatile("ldar %0,[%1]" : "=r"(v) : "r"(p) : "memory");
    uint64_t put = 0x123456789abcdef0ULL;
    p = b + 31;
    __asm__ volatile("stlr %0,[%1]" :: "r"(put), "r"(p) : "memory");
    int ok = !faults && v == 0x161514131211100fULL && b[31] == 0xf0 && b[38] == 0x12;
    printf("Unaligned acquire/release faults=%d value=%016llx bytes=%02x,%02x %s\n",
           faults, (unsigned long long)v, b[31], b[38], ok ? "PASS" : "FAIL");
    return !ok;
}
