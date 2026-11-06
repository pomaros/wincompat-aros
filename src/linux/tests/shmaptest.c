/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * MAP_SHARED of a disk file: bytes written through the mapping are seen by
 * read(2) while mapped, reach the file after msync and munmap, and a
 * write(2) shows up in the mapping. Prints SHMAPTEST PASS. */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <sys/stat.h>

static int fails;
static void expect(const char *what, int ok) { printf("SHMAPTEST %s: %s\n", what, ok ? "ok" : "FAILED"); if (!ok) ++fails; }

int main(void)
{
    const char *path = "/home/aros/shmaptest.bin";
    int fd = open(path, O_CREAT | O_TRUNC | O_RDWR, 0644);
    char zero[8192] = {0};
    write(fd, zero, sizeof(zero));
    char *m = mmap(NULL, 8192, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    expect("map", m != MAP_FAILED);
    memcpy(m + 100, "HEADER", 6);
    char b[8] = {0};
    pread(fd, b, 6, 100);
    expect("read sees the mapped write", !memcmp(b, "HEADER", 6));
    pwrite(fd, "FDWRITE", 7, 4000);
    expect("mapping sees the descriptor write", !memcmp(m + 4000, "FDWRITE", 7));
    memcpy(m + 5000, "SYNCED", 6);
    msync(m, 8192, MS_SYNC);
    munmap(m, 8192);
    close(fd);
    fd = open(path, O_RDONLY);
    memset(b, 0, sizeof(b)); pread(fd, b, 6, 100);
    expect("file has the mapped write after munmap", !memcmp(b, "HEADER", 6));
    memset(b, 0, sizeof(b)); pread(fd, b, 6, 5000);
    expect("file has the msync'd write", !memcmp(b, "SYNCED", 6));
    close(fd);
    unlink(path);
    /* Wine's grow_file: one byte past the end, then ftruncate */
    fd = open(path, O_CREAT | O_TRUNC | O_RDWR, 0644);
    expect("pwrite past the end", pwrite(fd, "", 1, 65536) == 1);
    ftruncate(fd, 65536);
    struct stat st;
    fstat(fd, &st);
    expect("file grown to 65536", st.st_size == 65536);
    close(fd);
    unlink(path);
    puts(fails ? "SHMAPTEST FAIL" : "SHMAPTEST PASS");
    return fails != 0;
}
