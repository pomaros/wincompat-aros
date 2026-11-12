/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Cost of the system calls a Battle.net launch makes most, one line each:
 * "SYSBENCH name ns_per_call calls". The same binary runs on Linux and under
 * LinuxHost; each loop is the bare call, so the figure is the round trip
 * through the kernel (and, on AROS, the controller). */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <time.h>
#include <unistd.h>

static uint64_t now(void)
{
    uint64_t c, f;
    __asm__ volatile("mrs %0, cntvct_el0" : "=r"(c));
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(f));
    return c / f * 1000000000u + c % f * 1000000000u / f;
}
#define BENCH(name, n, body) do { \
    uint64_t t0 = now(); \
    for (long i = 0; i < (n); ++i) { body; } \
    uint64_t t1 = now(); \
    printf("SYSBENCH %-22s %8llu %ld\n", name, (unsigned long long)((t1 - t0) / (n)), (long)(n)); \
    fflush(stdout); } while (0)

static int ping[2], pong[2];
static void *echo(void *unused)
{
    char b;
    (void)unused;
    while (read(ping[0], &b, 1) == 1 && b) if (write(pong[1], &b, 1) != 1) break;
    return NULL;
}

int main(int argc, char **argv)
{
    long n = argc > 1 ? atol(argv[1]) : 20000;
    /* argv[2]: a directory on the volume to measure (default /tmp) */
    const char *dir = argc > 2 ? argv[2] : "/tmp";
    char file[512], sym[512];
    snprintf(file, sizeof(file), "%s/sysbench.dat", dir);
    snprintf(sym, sizeof(sym), "%s/sysbench.lnk", dir);
    struct timespec ts;
    struct stat st;
    struct rusage ru;
    sigset_t set, old;
    char buf[4096], link[256];
    int p[2], fd, ep;
    struct epoll_event ev = {.events = EPOLLIN}, got;

    BENCH("getpid", n, syscall(SYS_getpid));
    BENCH("clock_gettime_boot", n, syscall(SYS_clock_gettime, CLOCK_BOOTTIME, &ts));
    BENCH("clock_gettime_libc", n, clock_gettime(CLOCK_BOOTTIME, &ts));
    sigemptyset(&set); sigaddset(&set, SIGUSR1);
    BENCH("rt_sigprocmask", n, sigprocmask(SIG_BLOCK, &set, &old); sigprocmask(SIG_SETMASK, &old, NULL));
    BENCH("getrusage", n, getrusage(RUSAGE_SELF, &ru));
    BENCH("sched_yield", n, syscall(SYS_sched_yield));

    if (pipe(p)) return 1;
    BENCH("pipe_write_read_1", n, if (write(p[1], "x", 1) != 1 || read(p[0], buf, 1) != 1) return 2);
    memset(buf, 7, sizeof(buf));
    BENCH("pipe_write_read_4k", n, if (write(p[1], buf, 4096) != 4096 || read(p[0], buf, 4096) != 4096) return 2);
    ep = epoll_create1(0);
    epoll_ctl(ep, EPOLL_CTL_ADD, p[0], &ev);
    BENCH("epoll_wait_empty", n, epoll_wait(ep, &got, 1, 0));

    mkdir("/tmp", 0777);
    fd = open(file, O_CREAT | O_RDWR | O_TRUNC, 0644);
    if (fd < 0) { printf("SYSBENCH open failed errno %d\n", errno); return 3; }
    if (write(fd, buf, 4096) != 4096) return 3;
    BENCH("pread_4k", n, if (pread(fd, buf, 4096, 0) != 4096) return 3);
    BENCH("pwrite_4k", n / 4, if (pwrite(fd, buf, 4096, 0) != 4096) return 3);
    BENCH("fstat", n, fstat(fd, &st));
    BENCH("stat_path", n / 4, stat(file, &st));
    BENCH("open_close", n / 4, close(open(file, O_RDONLY)));
    symlink(file, sym);
    {
        /* a directory listing, as Wine does to resolve a name case-insensitively */
        int d = open(dir, O_RDONLY | O_DIRECTORY);
        BENCH("getdents_dir", n / 16, { lseek(d, 0, SEEK_SET); while (syscall(SYS_getdents64, d, buf, sizeof(buf)) > 0) ; });
        BENCH("stat_missing", n / 4, stat("/nonexistent-sysbench", &st));
        close(d);
    }
    {
        /* Every file of the directory once, twice over: what a first touch
         * costs (no answer cached above the filesystem) and a second one. */
        static char names[4096][64];
        int count = 0, d = open(dir, O_RDONLY | O_DIRECTORY);
        long got;
        while (count < 4096 && (got = syscall(SYS_getdents64, d, buf, sizeof(buf))) > 0)
            for (long o = 0; o < got && count < 4096; ) {
                struct { uint64_t ino; int64_t off; unsigned short len; unsigned char type; char name[]; } *e = (void *)(buf + o);
                if (e->type == 8 && strlen(e->name) < 64) strcpy(names[count++], e->name);
                o += e->len;
            }
        close(d);
        for (int pass = 1; pass <= 2 && count; ++pass) {
            char path[640], label[32];
            uint64_t t0 = now();
            for (int i = 0; i < count; ++i) { snprintf(path, sizeof(path), "%s/%s", dir, names[i]); stat(path, &st); }
            uint64_t t1 = now();
            for (int i = 0; i < count; ++i) {
                snprintf(path, sizeof(path), "%s/%s", dir, names[i]);
                int f = open(path, O_RDONLY);
                if (f >= 0) { if (read(f, buf, 4096) < 0) return 5; close(f); }
            }
            uint64_t t2 = now();
            snprintf(label, sizeof(label), "each_file_stat_%d", pass);
            printf("SYSBENCH %-22s %8llu %d\n", label, (unsigned long long)((t1 - t0) / count), count);
            snprintf(label, sizeof(label), "each_file_open_read_%d", pass);
            printf("SYSBENCH %-22s %8llu %d\n", label, (unsigned long long)((t2 - t1) / count), count);
            fflush(stdout);
        }
    }
    BENCH("readlinkat", n / 4, readlink(sym, link, sizeof(link)));

    BENCH("mmap_munmap_64k", n / 4, { void *m = mmap(NULL, 65536, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); munmap(m, 65536); });
    BENCH("mmap_touch_munmap_64k", n / 8, { char *m = mmap(NULL, 65536, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); for (int k = 0; k < 65536; k += 4096) m[k] = 1; munmap(m, 65536); });
    {
        char *m = mmap(NULL, 65536, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        memset(m, 1, 65536);
        BENCH("mprotect_64k_toggle", n / 4, mprotect(m, 65536, PROT_READ); mprotect(m, 65536, PROT_READ | PROT_WRITE));
        BENCH("mprotect_4k_toggle", n / 4, mprotect(m, 4096, PROT_READ); mprotect(m, 4096, PROT_READ | PROT_WRITE));
    }
    {
        /* a round trip to another thread and back: the wake path */
        pthread_t t;
        char b = 1;
        if (pipe(ping) || pipe(pong) || pthread_create(&t, NULL, echo, NULL)) return 4;
        BENCH("thread_ping_pong", n / 4, if (write(ping[1], &b, 1) != 1 || read(pong[0], &b, 1) != 1) return 4);
        b = 0; if (write(ping[1], &b, 1) != 1) return 4;
        pthread_join(t, NULL);
    }
    unlink(sym); unlink(file);
    puts("SYSBENCH DONE");
    return 0;
}
