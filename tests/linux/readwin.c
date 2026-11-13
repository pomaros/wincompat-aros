/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * readwin [DIRECTORY]: what small reads of a disk file must return whatever
 * the controller keeps in memory for them (fs.c read-ahead): the bytes of
 * the file as they are now, after writes, appends and truncations made
 * through other descriptors. Prints READWIN PASS, or the step that failed.
 * The same program passes on Linux. */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { SIZE = 300 * 1024 };
static unsigned char want[SIZE + 65536], got[65536];
static unsigned char pattern(size_t i, unsigned salt) { return (unsigned char)((i * 2654435761u + salt) >> 13); }
static int fail(const char *step, long detail) { printf("READWIN FAIL %s %ld\n", step, detail); return 1; }

/* read the whole file from the start in pieces of `piece` and compare with want[0..size) */
static int sweep(int fd, size_t piece, size_t size, const char *step)
{
    size_t at = 0;
    if (lseek(fd, 0, SEEK_SET) != 0) return fail(step, -1);
    for (;;) {
        ssize_t r = read(fd, got, piece);
        if (r < 0) return fail(step, -2);
        if (r == 0) break;
        if (at + (size_t)r > size || memcmp(got, want + at, (size_t)r)) return fail(step, (long)at);
        at += (size_t)r;
    }
    return at == size ? 0 : fail(step, (long)at);
}

int main(int argc, char **argv)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/readwin.dat", argc > 1 ? argv[1] : "/home/aros");
    for (size_t i = 0; i < SIZE; ++i) want[i] = pattern(i, 1);
    int w = open(path, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (w < 0 || write(w, want, SIZE) != SIZE) return fail("create", 0);
    int r = open(path, O_RDONLY);
    if (r < 0) return fail("open", 0);
    if (sweep(r, 4096, SIZE, "sequential 4096") || sweep(r, 1000, SIZE, "sequential 1000") ||
        sweep(r, 7, SIZE, "sequential 7")) return 1;
    /* a write through another descriptor, inside what the reader has just read ahead */
    if (lseek(r, 0, SEEK_SET) != 0 || read(r, got, 512) != 512 || read(r, got, 512) != 512) return fail("prime", 0);
    for (size_t i = 2000; i < 9000; ++i) want[i] = pattern(i, 2);
    if (pwrite(w, want + 2000, 7000, 2000) != 7000) return fail("pwrite", 0);
    if (read(r, got, 4096) != 4096 || memcmp(got, want + 1024, 4096)) return fail("read after pwrite", 0);
    if (sweep(r, 512, SIZE, "sweep after pwrite")) return 1;
    /* an append after the reader saw the end */
    if (read(r, got, 100) != 0) return fail("end", 0);
    for (size_t i = SIZE; i < SIZE + 5000; ++i) want[i] = pattern(i, 3);
    if (pwrite(w, want + SIZE, 5000, SIZE) != 5000) return fail("append", 0);
    if (read(r, got, 100) != 100 || memcmp(got, want + SIZE, 100)) return fail("read after append", 0);
    if (sweep(r, 3000, SIZE + 5000, "sweep after append")) return 1;
    /* a truncation */
    if (ftruncate(w, 10000)) return fail("ftruncate", 0);
    if (sweep(r, 512, 10000, "sweep after truncate")) return 1;
    if (pread(r, got, 512, 20000) != 0) return fail("pread past end", 0);
    /* positional reads in no order */
    for (unsigned i = 0, seed = 7; i < 2000; ++i) {
        seed = seed * 1103515245u + 12345u;
        size_t at = (seed >> 8) % 9000, n = 1 + (seed >> 20) % 900;
        if (at + n > 10000) n = 10000 - at;
        if (pread(r, got, n, (off_t)at) != (ssize_t)n || memcmp(got, want + at, n)) return fail("pread", (long)at);
    }
    /* a duplicate shares the position */
    int d = dup(r);
    if (lseek(r, 100, SEEK_SET) != 100 || read(d, got, 50) != 50 || memcmp(got, want + 100, 50) ||
        read(r, got, 50) != 50 || memcmp(got, want + 150, 50)) return fail("dup", 0);
    /* truncate by open */
    int t = open(path, O_WRONLY | O_TRUNC);
    if (t < 0) return fail("open trunc", 0);
    if (lseek(r, 0, SEEK_SET) != 0 || read(r, got, 100) != 0) return fail("read after open trunc", 0);
    close(t); close(d); close(r); close(w); unlink(path);
    puts("READWIN PASS");
    return 0;
}
