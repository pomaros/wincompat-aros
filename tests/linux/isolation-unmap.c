/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Once munmap or mprotect has returned, no thread of the process may still
 * reach the pages through what a CPU remembers of the earlier mapping. The
 * main thread cycles a region through: read-write, no access (mprotect),
 * read-write, read-only (mprotect), unmapped (munmap), and mapped again with
 * fresh pages and a new pattern. Worker threads on the other CPU read and
 * write the region without pause, making system calls in between.
 *
 * Protocol: the main thread publishes a state (mode and sequence) only after
 * the call that establishes it has returned, and publishes a TRANSITION
 * state before any call that grants more access. A worker reads the state,
 * accesses a page, orders its access with a full barrier and reads the state
 * again: when the sequence did not change, the access happened entirely
 * under the published mode. Then a read or write that the mode forbids and
 * that completed is a failure, and so is a read in a mapped mode that does
 * not return the current pattern (a stale translation to the old pages).
 * The main thread waits until each worker has made a number of accesses in
 * each state before it moves on.
 *
 *   /bench/isolation-unmap [SECONDS [PAGES [WORKERS]]]
 *   Lines: "UNMAPTEST FAIL ...", "UNMAPTEST DONE seconds S cycles C
 *   accesses N faults F unexpected U failures M".
 *
 * Build: as isolation-native.c (-march=armv8.1-a for the write probe). */
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <setjmp.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

enum { OPEN, NONE, READONLY, UNMAPPED, TRANSITION, STOP };
static const char *const mode_name[] = { "open", "none", "readonly", "unmapped", "transition", "stop" };
/* mode in the low byte, generation of the pattern above it, sequence high */
static _Atomic uint64_t state;
#define STATE(seq, generation, mode) (((uint64_t)(seq) << 40) | ((uint64_t)(generation) << 8) | (mode))
#define S_MODE(s) ((unsigned)((s) & 0xff))
#define S_GEN(s) (((s) >> 8) & 0xffffffffULL)
#define S_SEQ(s) ((s) >> 40)
#define MAX_WORKERS 4
static _Atomic uint64_t acknowledged[MAX_WORKERS];
static _Atomic unsigned long failures, accesses, faults, unexpected;
static uintptr_t base;
static unsigned pages;

static __thread sigjmp_buf probe_jump;
static __thread volatile int probe_armed;
static void on_fault(int sig, siginfo_t *info, void *context)
{
    (void)info; (void)context;
    if (!probe_armed) { signal(sig, SIG_DFL); return; }
    probe_armed = 0;
    siglongjmp(probe_jump, 1);
}
__attribute__((noinline)) static int probe_read(uintptr_t address, uint64_t *value)
{
    if (sigsetjmp(probe_jump, 1)) return 0;
    probe_armed = 1;
    uint64_t v;
    __asm__ volatile("ldr %0, [%1]" : "=r"(v) : "r"(address) : "memory");
    probe_armed = 0;
    *value = v;
    return 1;
}
__attribute__((noinline)) static int probe_write(uintptr_t address)
{
    if (sigsetjmp(probe_jump, 1)) return 0;
    probe_armed = 1;
    __asm__ volatile("stadd wzr, [%0]" : : "r"(address) : "memory");
    probe_armed = 0;
    return 1;
}
static uint64_t pattern(uint64_t generation, unsigned page, unsigned word)
{
    return 0x5a00000000000000ULL ^ (generation << 24) ^ ((uint64_t)page << 12) ^ word;
}
static uint64_t seconds_now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec;
}

/* A fault taken while the handler's frame lands on a stack page this thread
 * never touched ends the thread under LinuxHost: touch the stack first. */
__attribute__((noinline)) static void prefault_stack(void)
{
    volatile char area[192 * 1024];
    for (unsigned i = 0; i < sizeof area; i += 1024) area[i] = 0;
}
static void *worker(void *argument)
{
    prefault_stack();
    unsigned index = (unsigned)(uintptr_t)argument;
    uint64_t rng = 0x9e3779b97f4a7c15ULL * (index + 1);
    unsigned long done = 0;
    for (;;) {
        uint64_t before = atomic_load_explicit(&state, memory_order_acquire);
        unsigned mode = S_MODE(before);
        if (mode == STOP) break;
        if (mode == TRANSITION) { sched_yield(); continue; }
        rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
        unsigned page = (unsigned)(rng % pages), word = (unsigned)((rng >> 32) % 512);
        uintptr_t address = base + page * 4096UL + word * 8UL;
        uint64_t value = 0;
        if (rng & 0x100000) getpid();
        int read_ok = probe_read(address, &value);
        int write_ok = (rng & 0x200000) ? probe_write(address) : -1;
        atomic_thread_fence(memory_order_seq_cst);
        uint64_t after = atomic_load_explicit(&state, memory_order_acquire);
        if (after != before) continue;   /* the main thread moved on meanwhile */
        atomic_fetch_add(&accesses, 1);
        int may_read = mode == OPEN || mode == READONLY, may_write = mode == OPEN;
        if (!read_ok) atomic_fetch_add(&faults, 1);
        if (read_ok && !may_read) {
            atomic_fetch_add(&failures, 1);
            printf("UNMAPTEST FAIL worker %u read completed in mode %s page %u value %016llx\n",
                index, mode_name[mode], page, (unsigned long long)value);
        }
        if (write_ok == 1 && !may_write) {
            atomic_fetch_add(&failures, 1);
            printf("UNMAPTEST FAIL worker %u write completed in mode %s page %u\n", index, mode_name[mode], page);
        }
        if (read_ok && may_read && value != pattern(S_GEN(before), page, word)) {
            atomic_fetch_add(&failures, 1);
            printf("UNMAPTEST FAIL worker %u stale content in mode %s page %u seen %016llx want %016llx\n",
                index, mode_name[mode], page, (unsigned long long)value,
                (unsigned long long)pattern(S_GEN(before), page, word));
        }
        /* Allowed access refused: not an isolation failure, but wrong. */
        if ((!read_ok && may_read) || (write_ok == 0 && may_write)) {
            atomic_fetch_add(&unexpected, 1);
            printf("UNMAPTEST unexpected fault worker %u mode %s page %u read %d write %d\n",
                index, mode_name[mode], page, read_ok, write_ok);
        }
        if (++done % 8 == 0) atomic_store_explicit(&acknowledged[index], S_SEQ(before) << 20 | (done & 0xfffff), memory_order_release);
    }
    return NULL;
}

static unsigned workers;
/* Every worker made at least a few accesses in state seq. */
static int wait_workers(uint64_t seq)
{
    uint64_t start = seconds_now();
    for (unsigned w = 0; w < workers; ++w) {
        uint64_t first = 0;
        int counted = 0;
        for (;;) {
            uint64_t ack = atomic_load_explicit(&acknowledged[w], memory_order_acquire);
            if ((ack >> 20) == seq) {
                uint64_t count = ack & 0xfffff;
                if (!counted) { first = count; counted = 1; }
                else if (((count - first) & 0xfffff) >= 24) break;
            }
            if (seconds_now() - start > 20) {
                printf("UNMAPTEST FAIL worker %u made no progress in state %llu\n", w, (unsigned long long)seq);
                return 0;
            }
            sched_yield();
        }
    }
    return 1;
}
static void fill(uint64_t generation)
{
    for (unsigned p = 0; p < pages; ++p)
        for (unsigned w = 0; w < 512; ++w)
            ((volatile uint64_t *)(base + p * 4096UL))[w] = pattern(generation, p, w);
}

int main(int argc, char **argv)
{
    unsigned long seconds = argc > 1 ? strtoul(argv[1], NULL, 0) : 60;
    pages = argc > 2 ? (unsigned)strtoul(argv[2], NULL, 0) : 16;
    workers = argc > 3 ? (unsigned)strtoul(argv[3], NULL, 0) : 1;
    if (workers < 1 || workers > MAX_WORKERS || pages < 1) return 2;
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_sigaction = on_fault;
    action.sa_flags = SA_SIGINFO | SA_NODEFER;
    sigaction(SIGSEGV, &action, NULL);
    sigaction(SIGBUS, &action, NULL);
    setvbuf(stdout, NULL, _IOLBF, 0);
    size_t bytes = (size_t)pages * 4096;
    void *p = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return 2;
    base = (uintptr_t)p;
    uint64_t seq = 1, generation = 1;
    fill(generation);
    atomic_store(&state, STATE(seq, generation, OPEN));
    pthread_t threads[MAX_WORKERS];
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_setstacksize(&attributes, 1 << 20);
    for (unsigned w = 0; w < workers; ++w)
        if (pthread_create(&threads[w], &attributes, worker, (void *)(uintptr_t)w)) return 2;
    uint64_t deadline = seconds_now() + seconds;
    unsigned long cycles = 0;
    int ok = wait_workers(seq);
    /* Publish a mode after the call that establishes it has returned; a
     * TRANSITION before any call that grants more access. */
#define PUBLISH(mode) do { ++seq; atomic_store_explicit(&state, STATE(seq, generation, mode), memory_order_release); \
        if ((mode) != TRANSITION && !wait_workers(seq)) ok = 0; } while (0)
    while (ok && seconds_now() < deadline) {
        if (mprotect(p, bytes, PROT_NONE)) break;
        PUBLISH(NONE);
        PUBLISH(TRANSITION);
        if (mprotect(p, bytes, PROT_READ | PROT_WRITE)) break;
        PUBLISH(OPEN);
        if (mprotect(p, bytes, PROT_READ)) break;
        PUBLISH(READONLY);
        PUBLISH(TRANSITION);
        if (mprotect(p, bytes, PROT_READ | PROT_WRITE)) break;
        PUBLISH(OPEN);
        if (munmap(p, bytes)) break;
        PUBLISH(UNMAPPED);
        PUBLISH(TRANSITION);
        if (mmap(p, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) != p) break;
        fill(++generation);
        PUBLISH(OPEN);
        ++cycles;
    }
    if (ok && seconds_now() < deadline) { printf("UNMAPTEST FAIL a call failed\n"); ok = 0; }
    atomic_store(&state, STATE(seq + 1, generation, STOP));
    for (unsigned w = 0; w < workers; ++w) pthread_join(threads[w], NULL);
    unsigned long f = atomic_load(&failures) + !ok;
    printf("UNMAPTEST DONE seconds %lu cycles %lu accesses %lu faults %lu unexpected %lu failures %lu\n",
        seconds, cycles, atomic_load(&accesses), atomic_load(&faults), atomic_load(&unexpected), f);
    return f != 0;
}
