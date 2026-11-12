/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * dosbench FILE [COUNT]: what the file operations of a volume cost a native
 * AROS program, in nanoseconds per call, without LinuxHost in between.
 * FILE is an existing file of at least 4 KiB; its directory is listed.
 * Lines: DOSBENCH name ns calls. Compare volumes by running it on each. */
#include <dirent.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <dos/dos.h>
#include <dos/dosextens.h>
#include <dos/exall.h>

static uint64_t ticks(void) { uint64_t v; __asm__ volatile("isb; mrs %0, cntvct_el0" : "=r"(v)); return v; }
static uint64_t hz(void) { uint64_t v; __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(v)); return v; }
static uint64_t frequency;
static void report(const char *name, uint64_t t0, long calls)
{
    uint64_t ns = (ticks() - t0) * 1000000000ULL / frequency;
    printf("DOSBENCH %-24s %10llu %ld\n", name, (unsigned long long)(ns / (uint64_t)calls), calls);
    fflush(stdout);
}
#define BENCH(name, n, body) do { uint64_t t0 = ticks(); for (long i = 0; i < (n); ++i) { body; } report(name, t0, (n)); } while (0)

int main(int argc, char **argv)
{
    if (argc < 2) { printf("usage: dosbench FILE [COUNT]\n"); return 5; }
    const char *file = argv[1];
    long n = argc > 2 ? atol(argv[2]) : 2000;
    static char dir[1024], buffer[65536];
    struct stat st;
    frequency = hz();
    snprintf(dir, sizeof(dir), "%s", file);
    *PathPart((STRPTR)dir) = 0;

    BPTR lock = Lock((CONST_STRPTR)file, SHARED_LOCK);
    if (!lock) { printf("cannot lock %s\n", file); return 10; }
    struct FileLock *fl = BADDR(lock);
    struct FileInfoBlock *fib = AllocDosObject(DOS_FIB, NULL);
    /* the cheapest packet a handler answers: one round trip between two tasks */
    BENCH("packet_round_trip", n, DoPkt(fl->fl_Task, ACTION_IS_FILESYSTEM, 0, 0, 0, 0, 0));
    BENCH("Examine", n, Examine(lock, fib));
    BENCH("DupLock_UnLock", n, UnLock(DupLock(lock)));
    UnLock(lock);
    BENCH("Lock_UnLock", n, UnLock(Lock((CONST_STRPTR)file, SHARED_LOCK)));
    BENCH("Open_Close", n, Close(Open((CONST_STRPTR)file, MODE_OLDFILE)));
    BENCH("stat", n, stat(file, &st));
    BENCH("open_close", n, close(open(file, O_RDONLY)));
    int fd = open(file, O_RDONLY);
    if (fd < 0) { printf("cannot open %s\n", file); return 10; }
    BENCH("fstat", n, fstat(fd, &st));
    BENCH("pread_4k", n, if (pread(fd, buffer, 4096, 0) != 4096) return 11);
    BENCH("lseek_read_4k", n, lseek(fd, 0, SEEK_SET); if (read(fd, buffer, 4096) != 4096) return 12);
    close(fd);

    long entries = 0, m = n / 50 ? n / 50 : 1;
    BPTR dl = Lock((CONST_STRPTR)dir, SHARED_LOCK);
    struct ExAllControl *control = AllocDosObject(DOS_EXALLCONTROL, NULL);
    BENCH("ExAll_directory", m, {
        BOOL more; control->eac_LastKey = 0; entries = 0;
        do { more = ExAll(dl, (struct ExAllData *)buffer, sizeof(buffer), ED_TYPE, control); entries += control->eac_Entries; } while (more);
    });
    BENCH("Examine_ExNext_directory", m, {
        entries = 0; Examine(dl, fib); while (ExNext(dl, fib)) ++entries;
    });
    UnLock(dl);
    BENCH("opendir_readdir", m, {
        DIR *d = opendir(dir); if (!d) return 13; while (readdir(d)) ; closedir(d);
    });
    printf("DOSBENCH entries %ld\nDOSBENCH DONE\n", entries);
    return 0;
}
