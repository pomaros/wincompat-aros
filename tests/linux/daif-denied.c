/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * A Linux process must not reach the interrupt masks. Native AROS tasks run
 * at EL0 with SCTLR_EL1.UMA set and use DAIF directly; the kernel withdraws
 * that whenever it returns under a restricted domain's translation root.
 * Every access to DAIF below must therefore be refused, on every way into
 * the domain: at once, after a system call, after another thread ran, after
 * a signal handler, after a preemption, and in a new thread.
 *
 * Each probe is a forked child that takes one way into the domain and then
 * executes one instruction. A child that gets past the instruction exits 0,
 * and that is the failure. The kernel ends a thread that executes a refused
 * system instruction; a personality that raised SIGILL instead would pass
 * the same way.
 *
 *   /bench/daif-denied [ROUNDS]     "DAIFTEST instruction: way ... PASS|FAIL"
 *                                   and "DAIFTEST DONE probes N failures M" */
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

enum { SET, READ, CLEAR, WRITE, INSTRUCTIONS };
static const char *const instruction_name[INSTRUCTIONS] = {
    "msr daifset, #3", "mrs x0, daif", "msr daifclr, #3", "msr daif, x0" };
enum { DIRECT, SYSCALL, YIELD, SIGNAL, PREEMPTED, THREAD, WAYS };
static const char *const way_name[WAYS] = {
    "at once", "after a system call", "after a yield", "after a signal", "after a preemption", "new thread" };

static volatile uint64_t observed;
__attribute__((noinline)) static void execute(int instruction)
{
    register uint64_t x0 __asm__("x0") = 0x3c0;
    switch (instruction) {
    case SET:   __asm__ volatile("msr daifset, #3"); break;
    case READ:  __asm__ volatile("mrs x0, daif" : "+r"(x0)); observed = x0; break;
    case CLEAR: __asm__ volatile("msr daifclr, #3"); break;
    default:    __asm__ volatile("msr daif, x0" : : "r"(x0)); break;
    }
}

static void on_usr1(int sig) { (void)sig; }
static volatile int thread_passed;
static void *thread_main(void *arg)
{
    execute(*(int *)arg);
    thread_passed = 1;
    return NULL;
}

/* In the child: take the way, execute, and report having got past it. */
static void child(int instruction, int way)
{
    volatile unsigned long spin;
    pthread_t thread;
    int i;

    switch (way) {
    case SYSCALL: for (i = 0; i < 20; ++i) getpid(); break;
    case YIELD: for (i = 0; i < 20; ++i) sched_yield(); break;
    case SIGNAL: signal(SIGUSR1, on_usr1); for (i = 0; i < 5; ++i) raise(SIGUSR1); break;
    case PREEMPTED: for (spin = 0; spin < 30000000; ++spin) ; break; /* several scheduler ticks */
    case THREAD:
        /* The kernel ends the thread, not the process: wait for it briefly. */
        pthread_create(&thread, NULL, thread_main, &instruction);
        for (i = 0; i < 100 && !thread_passed; ++i) usleep(10000);
        _exit(thread_passed ? 0 : 7);
    default: break;
    }
    execute(instruction);
    _exit(0);
}

int main(int argc, char **argv)
{
    unsigned long rounds = argc > 1 ? strtoul(argv[1], NULL, 0) : 3, round, probes = 0, failures = 0;
    int instruction, way, status;

    setvbuf(stdout, NULL, _IOLBF, 0);
    for (round = 0; round < rounds; ++round)
        for (instruction = 0; instruction < INSTRUCTIONS; ++instruction)
            for (way = 0; way < WAYS; ++way) {
                pid_t pid = fork();
                if (pid == 0) child(instruction, way);
                status = 0;
                if (pid < 0 || waitpid(pid, &status, 0) != pid) status = 0;
                int refused = !(WIFEXITED(status) && WEXITSTATUS(status) == 0);
                ++probes;
                if (!refused) ++failures;
                if (round == 0 || !refused)
                    printf("DAIFTEST %-16s %-20s status %04x %s\n", instruction_name[instruction],
                        way_name[way], (unsigned)status, refused ? "PASS" : "FAIL");
            }
    /* The parent took none of the instructions and still runs. */
    printf("DAIFTEST DONE probes %lu failures %lu\n", probes, failures);
    return failures != 0;
}
