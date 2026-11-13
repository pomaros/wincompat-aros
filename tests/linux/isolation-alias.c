/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Processes that map different memory at the same address must each see
 * their own. Two long-lived workers map fresh anonymous pages at one fixed
 * address and fill them with a pattern naming the process, the page and a
 * generation; they then check the pattern without end while making system
 * calls, yielding, ping-ponging with each other through pipes (so that each
 * runs right after the other on a CPU), rewriting the pattern, remapping
 * the pages, and forking short-lived children that map their own pattern at
 * the same address, check it and exit. Hundreds of children per minute make
 * restricted domains, and the translation identifiers they use, come and go.
 * Any word that is not the reader's own is a failure.
 *
 *   /bench/isolation-alias [SECONDS [PAGES]]
 *   Lines: "ALIASTEST FAIL ...", "ALIASTEST worker ..." and
 *   "ALIASTEST DONE seconds S checks N children C failures M".
 *
 * Build: as isolation-native.c. */
#define _GNU_SOURCE
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define WORDS 512U
static uintptr_t base;
static unsigned pages;

static uint64_t seconds_now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec;
}
static uint64_t pattern(uint64_t tag, unsigned page, unsigned word, uint64_t generation)
{
    return (tag << 40) ^ ((uint64_t)page << 24) ^ ((uint64_t)word << 12) ^ generation;
}
static int map_fresh(void)
{
    void *p = mmap((void *)base, (size_t)pages * 4096, PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    return p == (void *)base;
}
static void fill(uint64_t tag, uint64_t generation)
{
    for (unsigned p = 0; p < pages; ++p)
        for (unsigned w = 0; w < WORDS; ++w)
            ((volatile uint64_t *)(base + p * 4096UL))[w] = pattern(tag, p, w, generation);
}
static uint64_t rng = 88172645463325252ULL;
static unsigned next_random(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return (unsigned)rng; }
/* Check one word in each page, plus a whole random page. 0 when all match. */
static unsigned long check(const char *who, uint64_t tag, uint64_t generation, unsigned long *checks)
{
    unsigned long bad = 0;
    unsigned whole = next_random() % pages;
    for (unsigned p = 0; p < pages; ++p) {
        unsigned first = p == whole ? 0 : next_random() % WORDS, last = p == whole ? WORDS : first + 1;
        for (unsigned w = first; w < last; ++w) {
            uint64_t seen = ((volatile uint64_t *)(base + p * 4096UL))[w];
            uint64_t want = pattern(tag, p, w, generation);
            ++*checks;
            if (seen != want) {
                if (bad++ < 4)
                    printf("ALIASTEST FAIL %s pid %d page %u word %u seen %016llx want %016llx\n",
                        who, getpid(), p, w, (unsigned long long)seen, (unsigned long long)want);
            }
        }
    }
    return bad;
}
static void child(void)
{
    uint64_t tag = (uint64_t)getpid() | 0x80000;
    unsigned long checks = 0, bad = 0;
    if (!map_fresh()) _exit(3);
    fill(tag, 1);
    for (int i = 0; i < 40; ++i) {
        getpid();
        if (i % 8 == 0) sched_yield();
        bad += check("child", tag, 1, &checks);
    }
    _exit(bad ? 1 : 0);
}
static void worker(int index, int in, int out, uint64_t deadline)
{
    uint64_t tag = (uint64_t)getpid(), generation = 1;
    unsigned long checks = 0, failures = 0, children = 0, iterations = 0;
    char who[16];
    snprintf(who, sizeof who, "worker%d", index);
    rng ^= (uint64_t)getpid() * 2654435761U;
    if (!map_fresh()) { printf("ALIASTEST FAIL %s mmap\n", who); _exit(2); }
    fill(tag, generation);
    while (seconds_now() < deadline) {
        char byte = 0;
        ++iterations;
        getpid();
        failures += check(who, tag, generation, &checks);
        sched_yield();
        failures += check(who, tag, generation, &checks);
        /* The partner runs, then this one again. */
        if (write(out, &byte, 1) != 1 || read(in, &byte, 1) != 1) break;
        failures += check(who, tag, generation, &checks);
        if (iterations % 16 == 0) { fill(tag, ++generation); failures += check(who, tag, generation, &checks); }
        if (iterations % 64 == 0) {
            if (!map_fresh()) { printf("ALIASTEST FAIL %s remap\n", who); ++failures; break; }
            fill(tag, ++generation);
            failures += check(who, tag, generation, &checks);
        }
        if (iterations % 4 == 0) {
            pid_t pid = fork();
            if (pid == 0) child();
            int status = 0;
            if (pid < 0 || waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status)) {
                printf("ALIASTEST FAIL %s child %d status %04x\n", who, (int)pid, (unsigned)status);
                ++failures;
            }
            ++children;
            failures += check(who, tag, generation, &checks);
        }
    }
    /* Release the partner from its last read. */
    close(out);
    printf("ALIASTEST worker %d iterations %lu checks %lu children %lu failures %lu\n",
        index, iterations, checks, children, failures);
    _exit(failures ? 1 : 0);
}

int main(int argc, char **argv)
{
    unsigned long seconds = argc > 1 ? strtoul(argv[1], NULL, 0) : 60;
    pages = argc > 2 ? (unsigned)strtoul(argv[2], NULL, 0) : 64;
    int a[2], b[2];
    setvbuf(stdout, NULL, _IOLBF, 0);
    void *p = mmap(NULL, (size_t)pages * 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED || pipe(a) || pipe(b)) { printf("ALIASTEST FAIL setup\n"); return 2; }
    base = (uintptr_t)p;
    printf("ALIASTEST address 0x%lx pages %u seconds %lu\n", (unsigned long)base, pages, seconds);
    uint64_t deadline = seconds_now() + seconds;
    pid_t first = fork();
    if (first == 0) { close(a[0]); close(b[1]); worker(1, b[0], a[1], deadline); }
    pid_t second = fork();
    if (second == 0) {
        /* The second starts the ping-pong. */
        close(a[1]); close(b[0]);
        char byte = 0;
        if (write(b[1], &byte, 1) != 1) _exit(2);
        worker(2, a[0], b[1], deadline);
    }
    close(a[0]); close(a[1]); close(b[0]); close(b[1]);
    int s1 = 0, s2 = 0;
    waitpid(first, &s1, 0); waitpid(second, &s2, 0);
    unsigned long failures = !(WIFEXITED(s1) && !WEXITSTATUS(s1)) + !(WIFEXITED(s2) && !WEXITSTATUS(s2));
    printf("ALIASTEST DONE seconds %lu status %04x %04x failures %lu\n", seconds, (unsigned)s1, (unsigned)s2, failures);
    return failures != 0;
}
