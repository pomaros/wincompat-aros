/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * iostress [DIRECTORY [SECONDS]]: disk transfers from several threads and
 * processes at once, with everything that can happen to a file while a
 * transfer is under way: the same descriptor read and written by other
 * threads, other descriptors opened and closed, the file truncated and grown, and whole
 * processes killed in the middle. The controller makes these transfers
 * outside its lock (fs.c); what was written must be what is read, and the
 * system must survive. Every block of a file holds its own offset and a
 * tag of its file and process, so every part of a block read is either
 * zero (a hole, a fresh extension) or exactly right; a wrong one is reported
 * with the file it belongs to. Prints IOSTRESS DONE ... failures N.
 *
 * 150 seconds of it on an AFS+ volume filled that file system's reclaim
 * queue and lost a commit window (afsplus ADR-121, amendment of
 * 2026-11-13): run it for at least that long on a file system change. */
#define _GNU_SOURCE
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

enum { FILES = 4, BLOCK = 4096, BLOCKS = 256, THREADS = 6 };
static char dir[400];
static volatile int stop;
static long failures, transfers;
static int shared[FILES];
static unsigned me;   /* this process, set once: getpid() is a system call */

static void name(char *out, int file, int owner) { sprintf(out, "%s/iostress-%d-%d.dat", dir, owner, file); }
static void fill(unsigned char *b, int file, uint64_t block)
{
    /* the tag names the file and, above it, the process that owns it */
    for (int i = 0; i < BLOCK; i += 16) { uint64_t v[2] = {block, ((uint64_t)me << 32) | (0x1057e55u * (unsigned)(file + 1))}; memcpy(b + i, v, 16); }
}
static int good(const unsigned char *b, int file, uint64_t block, const char *how)
{
    /* A read that crosses a truncation sees part of the block as zeros:
     * each 16-byte unit is zero or right, never anything else. */
    unsigned char want[BLOCK];
    static const unsigned char zero[16];
    fill(want, file, block);
    for (int i = 0; i < BLOCK; i += 16)
        if (memcmp(b + i, zero, 16) && memcmp(b + i, want + i, 16)) {
            static int said;
            uint64_t got[2];
            memcpy(got, b + i, 16);
            if (!__sync_lock_test_and_set(&said, 1))
                printf("IOSTRESS wrong data, %s: process %d file %d block %llu at byte %d holds block %llu of process %u file %lld\n", how,
                    (int)me, file, (unsigned long long)block, i, (unsigned long long)got[0], (unsigned)(got[1] >> 32),
                    (unsigned)got[1] % 0x1057e55u ? -1LL : (long long)((unsigned)got[1] / 0x1057e55u) - 1);
            return 0;
        }
    return 1;
}
static unsigned next(unsigned *seed) { return *seed = *seed * 1103515245u + 12345u; }

static void *worker(void *argument)
{
    unsigned seed = (unsigned)(size_t)argument * 2654435761u + (unsigned)getpid();
    unsigned char b[BLOCK];
    int owner = getpid();
    while (!stop) {
        int file = (int)(next(&seed) >> 8) % FILES;
        uint64_t block = (next(&seed) >> 8) % BLOCKS;
        unsigned what = (next(&seed) >> 8) % 100;
        int fd = shared[file];
        if (what < 45) {
            ssize_t r = pread(fd, b, BLOCK, (off_t)(block * BLOCK));
            if (r == BLOCK && !good(b, file, block, "shared descriptor")) __sync_fetch_and_add(&failures, 1);
        } else if (what < 85) {
            fill(b, file, block);
            pwrite(fd, b, BLOCK, (off_t)(block * BLOCK));
        } else if (what < 90) {
            ftruncate(fd, (off_t)(((next(&seed) >> 8) % BLOCKS) * BLOCK));
        } else if (what < 96) {            /* a descriptor of its own, read through and closed */
            char path[512]; name(path, file, owner);
            int own = open(path, O_RDWR);
            if (own >= 0) {
                for (int k = 0; k < 8; ++k) {   /* read() moves on by what it got: a short one ends the run */
                    ssize_t r = read(own, b, BLOCK);
                    if (r != BLOCK) break;
                    if (!good(b, file, (uint64_t)k, "own descriptor")) __sync_fetch_and_add(&failures, 1);
                }
                close(own);
            }
        } else {                            /* one more descriptor on the file, opened and closed while others transfer */
            char path[512]; name(path, file, owner);
            int more = open(path, O_RDWR | O_CREAT, 0644);
            if (more >= 0) { fill(b, file, block); pwrite(more, b, BLOCK, (off_t)(block * BLOCK)); close(more); }
        }
        __sync_fetch_and_add(&transfers, 1);
    }
    return NULL;
}
static int run(int seconds)
{
    int owner = getpid();
    me = (unsigned)owner;
    for (int f = 0; f < FILES; ++f) { char path[512]; name(path, f, owner); shared[f] = open(path, O_RDWR | O_CREAT | O_TRUNC, 0644); if (shared[f] < 0) return 2; }
    pthread_t t[THREADS];
    for (size_t i = 0; i < THREADS; ++i) pthread_create(&t[i], NULL, worker, (void *)(i + 1));
    sleep((unsigned)seconds);
    stop = 1;
    for (int i = 0; i < THREADS; ++i) pthread_join(t[i], NULL);
    for (int f = 0; f < FILES; ++f) { char path[512]; close(shared[f]); name(path, f, owner); unlink(path); }
    return failures ? 1 : 0;
}
int main(int argc, char **argv)
{
    snprintf(dir, sizeof(dir), "%s", argc > 1 ? argv[1] : "/home/aros");
    int seconds = argc > 2 ? atoi(argv[2]) : 60;
    time_t end = time(NULL) + seconds;
    long killed = 0, bad = 0, rounds = 0;
    /* two processes at a time; one runs to its end, the other is killed in the middle of its transfers */
    while (time(NULL) < end) {
        pid_t whole = fork();
        if (!whole) _exit(run(4));
        pid_t victim = fork();
        if (!victim) _exit(run(30));
        usleep(1500000);
        kill(victim, SIGKILL);
        int status;
        waitpid(victim, &status, 0); ++killed;
        waitpid(whole, &status, 0);
        if (!WIFEXITED(status) || WEXITSTATUS(status)) {
            ++bad;
            if (bad <= 5) printf("IOSTRESS round %ld: the whole process ended with status %x\n", rounds, status);
        }
        ++rounds;
    }
    printf("IOSTRESS DONE rounds %ld killed %ld failures %ld\n", rounds, killed, bad);
    return bad != 0;
}
