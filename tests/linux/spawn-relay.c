/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char **environ;
static long milliseconds(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000L + t.tv_nsec / 1000000;
}

static int child(int argc, char **argv)
{
    char cwd[256], input[6] = {0};
    int detached = !strcmp(argv[2], "1");
    const char *token = getenv("SPAWN_RELAY_TOKEN");
    int ok = argc == 4 && !strcmp(argv[3], "space and \"quote\"") &&
             token && !strcmp(token, "private test environment") &&
             getcwd(cwd, sizeof(cwd)) && !strcmp(cwd, "/tmp");
    if (detached) ok = ok && getsid(0) == getpid() && read(0, input, 5) == 0;
    else ok = ok && read(0, input, 5) == 5 && !strcmp(input, "input");
    dprintf(detached ? 2 : 1, "RELAY_CHILD_%s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--child")) return child(argc, argv);
    if (argc != 3) return 2; /* absolute relay and fixture paths */
    volatile unsigned char *memory = malloc(96U * 1024U * 1024U);
    if (!memory) return 3;
    for (size_t n = 0; n < 96U * 1024U * 1024U; n += 4096) memory[n] = (unsigned char)(n / 4096);
    if (setenv("SPAWN_RELAY_TOKEN", "private test environment", 1)) return 4;
    for (int detach = 0; detach < 2; ++detach) {
        int input[2], output[2], directory, status = 0;
        char in[32], out[32], dir[32], mode[2] = {(char)('0' + detach), 0};
        pid_t pid;
        if (pipe2(input, O_CLOEXEC) || pipe2(output, O_CLOEXEC)) return 5;
        directory = open("/tmp", O_DIRECTORY | O_CLOEXEC);
        if (directory < 0 || write(input[1], "input", 5) != 5) return 6;
        close(input[1]);
        snprintf(in, sizeof(in), "%d", input[0]);
        snprintf(out, sizeof(out), "%d", output[1]);
        snprintf(dir, sizeof(dir), "%d", directory);
        char *args[] = {argv[1], mode, in, out, dir, "1", "/missing-alternate-loader",
                        argv[2], "--child", mode, "space and \"quote\"", NULL};
        posix_spawn_file_actions_t actions;
        if (posix_spawn_file_actions_init(&actions) ||
            posix_spawn_file_actions_adddup2(&actions, input[0], input[0]) ||
            posix_spawn_file_actions_adddup2(&actions, output[1], output[1]) ||
            posix_spawn_file_actions_adddup2(&actions, directory, directory) ||
            posix_spawn_file_actions_adddup2(&actions, output[1], 2)) return 7;
        long start = milliseconds();
        int rc = posix_spawn(&pid, argv[1], &actions, NULL, args, environ);
        posix_spawn_file_actions_destroy(&actions);
        close(input[0]); close(output[1]); close(directory);
        if (rc) { printf("RELAY_SPAWN error=%d\n", rc); return 8; }
        if (waitpid(pid, &status, 0) != pid || status) return 9;
        fcntl(output[0], F_SETFL, O_NONBLOCK);
        char response[256] = {0}; size_t used = 0;
        while (used < sizeof(response) - 1 && milliseconds() - start < 15000) {
            ssize_t got = read(output[0], response + used, sizeof(response) - used - 1);
            if (got > 0) used += (size_t)got;
            else if (!got) break;
            else if (errno != EAGAIN && errno != EINTR) return 10;
            if (strchr(response, '\n')) break;
            usleep(10000);
        }
        close(output[0]);
        printf("RELAY detach=%d elapsed_ms=%ld response=%s", detach, milliseconds() - start, response);
        if (strcmp(response, "RELAY_CHILD_PASS\n")) return 11;
    }
    for (size_t n = 0; n < 96U * 1024U * 1024U; n += 4096)
        if (memory[n] != (unsigned char)(n / 4096)) return 12;
    free((void *)memory);
    puts("SPAWN_RELAY_PASS");
    return 0;
}
