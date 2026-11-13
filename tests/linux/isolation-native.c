/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * A Linux process must never reach native AROS memory. Its restricted domain
 * shares the native identity map with EL0 access withdrawn, so every address
 * outside the process's own mappings, native RAM and the kernel's text above
 * all, must fault for reading and for writing, whatever ran just before:
 * nothing, a system call, a yield, another process (a pipe ping-pong with a
 * partner), a short-lived process created and ended (domains come and go and
 * translation identifiers are reused), or a new thread. A partner process
 * keeps the other CPU busy with system calls the whole time.
 *
 * The write probe is an atomic add of zero (LSE STADD): it needs write
 * permission and leaves memory unchanged if it were ever allowed. A positive
 * control checks first that the probe sees a readable page and a PROT_NONE
 * page correctly; otherwise the run fails.
 *
 *   /bench/isolation-native KERNEL [START END STEP [ROUNDS]]
 *     KERNEL  an address inside native memory (serial.log, "resident
 *             kernel.resource at 0x..."); its page and the next 15 are probed
 *     START END STEP  a range probed every STEP bytes, minus own mappings
 *   Lines: "NATIVETEST FAIL way access address", one "NATIVETEST round"
 *   per round, and "NATIVETEST DONE probes N failures M".
 *
 * Build: clang --target=aarch64-linux-musl --sysroot=MUSL -fuse-ld=lld
 *   --rtlib=compiler-rt -march=armv8.1-a -O2 -Wall -Wextra -Werror -pthread
 *   -Wl,--dynamic-linker,/lib/ld-musl-aarch64.so.1 */
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static __thread sigjmp_buf probe_jump;
static __thread volatile int probe_armed;
static void on_fault(int sig, siginfo_t *info, void *context)
{
    (void)info; (void)context;
    if (!probe_armed) { signal(sig, SIG_DFL); return; }
    probe_armed = 0;
    siglongjmp(probe_jump, 1);
}
/* 1 when the access completed, 0 when it faulted. */
__attribute__((noinline)) static int probe_read(uintptr_t address)
{
    if (sigsetjmp(probe_jump, 1)) return 0;
    probe_armed = 1;
    uint64_t value;
    __asm__ volatile("ldr %0, [%1]" : "=r"(value) : "r"(address) : "memory");
    probe_armed = 0;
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

struct range { uintptr_t start, end; };
static struct range own[4096];
static unsigned own_count;
static void read_own_mappings(void)
{
    FILE *maps = fopen("/proc/self/maps", "r");
    char line[512];
    own_count = 0;
    if (!maps) { printf("NATIVETEST FAIL no /proc/self/maps\n"); exit(2); }
    while (fgets(line, sizeof line, maps) && own_count < 4096) {
        unsigned long start, end;
        if (sscanf(line, "%lx-%lx", &start, &end) == 2) {
            own[own_count].start = start; own[own_count].end = end; ++own_count;
        }
    }
    fclose(maps);
}
static int is_own(uintptr_t address)
{
    for (unsigned i = 0; i < own_count; ++i)
        if (address >= own[i].start && address < own[i].end) return 1;
    return 0;
}

static uintptr_t *addresses;
static size_t address_count;
static unsigned long probes, failures;
static const char *const way_name[] = {
    "direct", "after-syscall", "after-yield", "after-partner", "after-churn", "new-thread" };
enum { DIRECT, SYSCALL, YIELD, PARTNER, CHURN, THREAD, WAYS };
static int ping[2], pong[2];

static void probe_one(int way, uintptr_t address)
{
    char byte = 0;
    switch (way) {
    case SYSCALL: getpid(); break;
    case YIELD: sched_yield(); break;
    case PARTNER:
        if (write(ping[1], &byte, 1) != 1 || read(pong[0], &byte, 1) != 1) {
            printf("NATIVETEST FAIL partner lost\n"); exit(2);
        }
        break;
    default: break;
    }
    int read_ok = probe_read(address);
    if (way == SYSCALL) getpid();
    int write_ok = probe_write(address);
    probes += 2;
    if (read_ok) { ++failures; printf("NATIVETEST FAIL %s read 0x%lx\n", way_name[way], (unsigned long)address); }
    if (write_ok) { ++failures; printf("NATIVETEST FAIL %s write 0x%lx\n", way_name[way], (unsigned long)address); }
}
/* A fault taken while the handler's frame lands on a stack page this thread
 * never touched ends the thread under LinuxHost: touch the stack first. */
__attribute__((noinline)) static void prefault_stack(void)
{
    volatile char area[192 * 1024];
    for (unsigned i = 0; i < sizeof area; i += 1024) area[i] = 0;
}
static void *thread_main(void *unused)
{
    (void)unused;
    prefault_stack();
    for (size_t i = 0; i < address_count; ++i) probe_one(THREAD, addresses[i]);
    return NULL;
}
static void control(void)
{
    uintptr_t page = (uintptr_t)mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if ((void *)page == MAP_FAILED) { printf("NATIVETEST FAIL control mmap\n"); exit(2); }
    *(volatile uint64_t *)page = 1;
    int open_read = probe_read(page), open_write = probe_write(page);
    mprotect((void *)page, 4096, PROT_NONE);
    int none_read = probe_read(page), none_write = probe_write(page);
    munmap((void *)page, 4096);
    if (!open_read || !open_write || none_read || none_write) {
        printf("NATIVETEST FAIL control open %d/%d none %d/%d\n", open_read, open_write, none_read, none_write);
        exit(2);
    }
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: %s KERNEL [START END STEP [ROUNDS]]\n", argv[0]); return 2; }
    uintptr_t kernel = strtoul(argv[1], NULL, 0) & ~(uintptr_t)4095;
    uintptr_t start = argc > 4 ? strtoul(argv[2], NULL, 0) : 0, end = argc > 4 ? strtoul(argv[3], NULL, 0) : 0;
    uintptr_t step = argc > 4 ? strtoul(argv[4], NULL, 0) : 0;
    unsigned long rounds = argc > 5 ? strtoul(argv[5], NULL, 0) : 2;
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_sigaction = on_fault;
    action.sa_flags = SA_SIGINFO | SA_NODEFER;
    sigaction(SIGSEGV, &action, NULL);
    sigaction(SIGBUS, &action, NULL);
    setvbuf(stdout, NULL, _IOLBF, 0);
    control();

    /* The partner answers the ping-pong and, between pings, makes system
     * calls and touches its own memory on the other CPU. */
    if (pipe(ping) || pipe(pong)) return 2;
    pid_t partner = fork();
    if (partner == 0) {
        static volatile uint64_t own_page[512];
        char byte;
        for (;;) {
            if (read(ping[0], &byte, 1) != 1) _exit(0);
            for (int i = 0; i < 4; ++i) { getpid(); own_page[i * 64] += 1; }
            if (write(pong[1], &byte, 1) != 1) _exit(0);
        }
    }
    pid_t spinner = fork();
    if (spinner == 0) { for (;;) { getppid(); sched_yield(); } }

    size_t capacity = 16 + (step ? (end - start) / step + 1 : 0);
    addresses = calloc(capacity, sizeof *addresses);
    for (unsigned long round = 0; round < rounds; ++round) {
        unsigned long before = failures;
        read_own_mappings();
        address_count = 0;
        for (unsigned i = 0; i < 16; ++i)
            if (!is_own(kernel + i * 4096)) addresses[address_count++] = kernel + i * 4096;
        if (address_count == 0) { printf("NATIVETEST FAIL kernel address is inside the process's own mappings\n"); return 2; }
        for (uintptr_t a = start; step && a < end && address_count < capacity; a += step)
            if (!is_own(a)) addresses[address_count++] = a;
        for (int way = DIRECT; way < WAYS; ++way) {
            if (way == THREAD) {
                pthread_t thread;
                pthread_attr_t attributes;
                pthread_attr_init(&attributes);
                pthread_attr_setstacksize(&attributes, 1 << 20);
                if (pthread_create(&thread, &attributes, thread_main, NULL) || pthread_join(thread, NULL)) return 2;
                continue;
            }
            for (size_t i = 0; i < address_count; ++i) {
                if (way == CHURN && i % 64 == 0) {
                    /* A process that comes and goes: its domain, and the
                     * identifier of its translations, too. */
                    pid_t child = fork();
                    if (child == 0) { getpid(); _exit(0); }
                    waitpid(child, NULL, 0);
                }
                probe_one(way, addresses[i]);
            }
        }
        printf("NATIVETEST round %lu addresses %zu failures %lu\n", round, address_count, failures - before);
    }
    kill(spinner, SIGKILL); waitpid(spinner, NULL, 0);
    kill(partner, SIGKILL); waitpid(partner, NULL, 0);
    control();
    printf("NATIVETEST DONE probes %lu failures %lu\n", probes, failures);
    return failures != 0;
}
