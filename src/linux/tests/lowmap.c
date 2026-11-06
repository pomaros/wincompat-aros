/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * Wine's low-memory mapping sequence for a WoW64 process: reserve the low
 * area, map pieces with MAP_FIXED, remap a neighbour, then read a page that
 * was never unmapped. Prints LOWMAP PASS or the step that lost the page. */
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static volatile int step;
static void segv(int sig, siginfo_t *si, void *uc)
{
    (void)sig; (void)uc;
    printf("LOWMAP FAIL step %d fault at %p\n", step, si->si_addr);
    fflush(stdout);
    _exit(1);
}
static void *map(void *a, size_t len, int prot, int flags)
{
    void *p = mmap(a, len, prot, flags | MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p != a) { printf("LOWMAP FAIL mmap %p -> %p\n", a, p); _exit(1); }
    return p;
}
int main(void)
{
    struct sigaction sa = {0};
    sa.sa_sigaction = segv; sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, 0);
    map((void *)0x10000, 0x67ff0000, PROT_NONE, MAP_FIXED_NOREPLACE | MAP_NORESERVE);
    map((void *)0x10000, 0x2000, PROT_READ | PROT_WRITE, MAP_FIXED);
    char *p = map((void *)0x20000, 0x2000, PROT_READ | PROT_WRITE, MAP_FIXED);
    strcpy(p + 0x59e, "kept");
    map((void *)0x30000, 0x100000, PROT_READ | PROT_WRITE, MAP_FIXED);
    step = 1; if (strcmp(p + 0x59e, "kept")) { puts("LOWMAP FAIL step 1 data"); return 1; }
    map((void *)0x10000, 0x2000, PROT_NONE, MAP_FIXED | MAP_NORESERVE);
    step = 2; if (strcmp(p + 0x59e, "kept")) { puts("LOWMAP FAIL step 2 data"); return 1; }
    map((void *)0x10000, 0x10000, PROT_READ | PROT_WRITE, MAP_FIXED);
    step = 3; if (strcmp(p + 0x59e, "kept")) { puts("LOWMAP FAIL step 3 data"); return 1; }
    if (mprotect((void *)0x10000, 0x10000, PROT_READ | PROT_WRITE | PROT_EXEC)) { puts("LOWMAP FAIL mprotect rwx"); return 1; }
    step = 4; if (strcmp(p + 0x59e, "kept")) { puts("LOWMAP FAIL step 4 data"); return 1; }
    *(volatile char *)0x10000 = 1;
    step = 5; if (strcmp(p + 0x59e, "kept")) { puts("LOWMAP FAIL step 5 data"); return 1; }
    munmap((void *)0x30000, 0x100000);
    step = 6; if (strcmp(p + 0x59e, "kept")) { puts("LOWMAP FAIL step 6 data"); return 1; }
    puts("LOWMAP PASS");
    return 0;
}
