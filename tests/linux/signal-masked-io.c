/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static int fds[2];
static pthread_t reader;
static volatile sig_atomic_t handled;
static volatile sig_atomic_t second_handled;
static atomic_int sent;
static int mode;
static void handler(int sig) { (void)sig; ++handled; }
static void second_handler(int sig) { (void)sig; ++second_handled; }
static void *sender(void *unused)
{
    (void)unused;
    usleep(200000);
    int error = pthread_kill(reader, SIGUSR1);
    if (mode == 4) error |= pthread_kill(reader, SIGUSR2);
    atomic_store(&sent, 1);
    usleep(200000);
    if (mode == 1) {
        char data[4096];
        if (read(fds[0], data, sizeof(data)) <= 0) return (void *)1;
    } else if (mode != 3 && write(fds[1], "x", 1) != 1) return (void *)1;
    return (void *)(long)error;
}
static long millis(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
static int check(int selected)
{
    mode = selected; handled = second_handled = 0; atomic_store(&sent, 0);
    struct sigaction action = {.sa_handler = handler};
    struct sigaction second = {.sa_handler = second_handler};
    sigset_t mask;
    pthread_t worker;
    sigemptyset(&action.sa_mask);
    sigemptyset(&second.sa_mask);
    sigemptyset(&mask); sigaddset(&mask, SIGUSR1);
    if (sigaction(SIGUSR1, &action, NULL) || pthread_sigmask(mode == 2 ? SIG_UNBLOCK : SIG_BLOCK, &mask, NULL) || pipe(fds)) return 2;
    if (sigaction(SIGUSR2, &second, NULL)) return 2;
    if (mode == 1) {
        char data[4096] = {0};
        int flags = fcntl(fds[1], F_GETFL);
        if (flags < 0 || fcntl(fds[1], F_SETFL, flags | O_NONBLOCK)) return 2;
        size_t filled = 0;
        ssize_t written;
        while ((written = write(fds[1], data, sizeof(data))) > 0) {
            filled += written;
            if (filled > 16 * 1024 * 1024) return 2;
        }
        if (errno != EAGAIN || !filled || fcntl(fds[1], F_SETFL, flags)) return 2;
    }
    reader = pthread_self();
    if (pthread_create(&worker, NULL, sender, NULL)) return 2;
    if (mode == 5) while (!atomic_load(&sent)) { /* pending before read admission */ }
    char c = 0;
    long start = millis();
    struct pollfd pollfd = {.fd = fds[0], .events = POLLIN};
    ssize_t got = mode == 1 ? write(fds[1], "x", 1) : mode == 3 ? poll(&pollfd, 1, 300) : read(fds[0], &c, 1);
    int error = errno, before = handled;
    long elapsed = millis() - start;
    void *result = NULL;
    if (pthread_join(worker, &result)) return 2;
    if (pthread_sigmask(SIG_UNBLOCK, &mask, NULL)) return 2;
    int okay = handled == 1 && !result;
    if (mode == 2) okay &= got == -1 && error == EINTR && before == 1;
    else if (mode == 4) okay &= got == -1 && error == EINTR && before == 0 && second_handled == 1;
    else {
        okay &= before == 0;
        if (mode == 3) okay &= got == 0 && elapsed >= 280 && elapsed < 1000;
        else okay &= got == 1 && (mode == 1 || c == 'x');
    }
    printf("SIGNAL_MASKED_IO %s mode=%d result=%ld errno=%d before=%d after=%d sender=%ld elapsed_ms=%ld\n",
           okay ? "PASS" : "FAIL", mode, (long)got, got < 0 ? error : 0, before, handled, (long)result, elapsed);
    close(fds[0]); close(fds[1]);
    return !okay;
}
int main(void)
{
    int failed = 0;
    for (int i = 0; i < 6; ++i) failed += check(i);
    printf("SIGNAL_MASKED_IO cases=6 failed=%d %s\n", failed, failed ? "FAIL" : "PASS");
    return !!failed;
}
