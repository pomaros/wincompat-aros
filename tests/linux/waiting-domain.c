/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdatomic.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static int pipefd[2];
static atomic_int ready;
static volatile sig_atomic_t signaled;
static void handler(int sig) { (void)sig; signaled = 1; }
static void *reader(void *unused)
{
    (void)unused;
    char byte;
    atomic_store(&ready, 1);
    int result = read(pipefd[0], &byte, 1);
    return (void *)(long)(result != -1 || errno != EINTR || !signaled);
}
extern char **environ;
int main(int argc, char **argv)
{
    if (argc == 2) return 23;
    pid_t child;
    char *args[] = {argv[0], "child", NULL};
    if (posix_spawn(&child, argv[0], NULL, NULL, args, environ)) return 1;
    int status;
    if (waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status) != 23) return 2;
    child = fork();
    if (child < 0) return 3;
    if (!child) { usleep(20000); _exit(17); }
    if (waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status) != 17) return 4;
    struct sigaction sa = {.sa_handler = handler};
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGUSR1, &sa, NULL) || pipe(pipefd)) return 5;
    pthread_t thread;
    if (pthread_create(&thread, NULL, reader, NULL)) return 6;
    while (!atomic_load(&ready)) usleep(1000);
    usleep(50000);
    if (pthread_kill(thread, SIGUSR1)) return 7;
    void *result;
    if (pthread_join(thread, &result) || result) return 8;
    close(pipefd[0]); close(pipefd[1]);
    puts("WAITING-DOMAIN PASS spawn fork wait timer signal interrupted pipe join");
    return 0;
}
