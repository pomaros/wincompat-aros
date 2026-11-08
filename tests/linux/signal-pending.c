/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
static volatile sig_atomic_t one, two, depth, maxdepth, nested;
static void first(int sig)
{
    (void)sig;
    ++depth;
    if (depth > maxdepth) maxdepth = depth;
    ++one;
    if (nested && one == 2) {
        raise(SIGUSR1);
        raise(SIGUSR2);
    }
    --depth;
}
static void second(int sig) { (void)sig; ++two; }
#define CHECK(x) do { if (!(x)) { printf("SIGNAL_PENDING FAIL line=%d one=%d two=%d depth=%d\n", __LINE__, one, two, maxdepth); return 1; } } while (0)
int main(void)
{
    struct sigaction a = {.sa_handler = first}, b = {.sa_handler = second};
    sigemptyset(&a.sa_mask); sigaddset(&a.sa_mask, SIGUSR2); sigemptyset(&b.sa_mask);
    CHECK(!sigaction(SIGUSR1, &a, NULL) && !sigaction(SIGUSR2, &b, NULL));
    sigset_t mask, old;
    sigemptyset(&mask); sigaddset(&mask, SIGUSR1);
    CHECK(!sigprocmask(SIG_BLOCK, &mask, &old));
    CHECK(!raise(SIGUSR1) && !raise(SIGUSR1));
    CHECK(!one);
    CHECK(!raise(SIGUSR2) && two == 1);
    CHECK(!sigprocmask(SIG_SETMASK, &old, NULL));
    CHECK(one == 1); /* A blocked ordinary signal coalesces and survives. */
    nested = 1;
    CHECK(!raise(SIGUSR1));
    CHECK(one == 3 && two == 2 && maxdepth == 1);
    struct sigaction ignored = {.sa_handler = SIG_IGN};
    sigemptyset(&ignored.sa_mask);
    sigset_t second_mask;
    sigemptyset(&second_mask); sigaddset(&second_mask, SIGUSR2);
    CHECK(!sigaction(SIGUSR2, &ignored, NULL));
    CHECK(!sigprocmask(SIG_BLOCK, &second_mask, &old) && !raise(SIGUSR2));
    CHECK(!sigaction(SIGUSR2, &b, NULL));
    CHECK(!sigprocmask(SIG_SETMASK, &old, NULL) && two == 2);
    nested = 0;
    CHECK(!sigprocmask(SIG_BLOCK, &mask, &old) && !raise(SIGUSR1));
    pid_t child = fork();
    CHECK(child >= 0);
    if (!child) {
        if (sigprocmask(SIG_SETMASK, &old, NULL) || one != 3) _exit(2);
        _exit(0);
    }
    int status;
    CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && !WEXITSTATUS(status));
    CHECK(!sigprocmask(SIG_SETMASK, &old, NULL) && one == 4);
    puts("SIGNAL_PENDING PASS blocked/coalesced, unblocked delivery, handler mask, deferred self-signal, fork isolation");
    return 0;
}
