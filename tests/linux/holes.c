/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * holes [DIRECTORY]: what a file holds where nothing was written. A file is
 * shortened and grown again, and written beyond its end; the blocks in
 * between must read as zeros, never as what the file or another file held
 * there before. Prints HOLES PASS, or HOLES FAIL and the first wrong block. */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static unsigned char b[4096], z[4096], p[4096];
static int zero(int fd, long block, const char *what) { ssize_t r = pread(fd, b, 4096, block * 4096); if (r != 4096 || memcmp(b, z, 4096)) { int i = 0; while (r == 4096 && i < 4096 && !b[i]) ++i; printf("HOLES FAIL %s block %ld: read %ld, first nonzero at %d value %02x\n", what, block, (long)r, i, r == 4096 && i < 4096 ? b[i] : 0); return 1; } return 0; }
int main(int argc, char **argv)
{
    char path[512]; snprintf(path, sizeof(path), "%s/holes.dat", argc > 1 ? argv[1] : "/home/aros");
    memset(p, 0xa5, sizeof(p));
    int bad = 0, fd = open(path, O_RDWR | O_CREAT | O_TRUNC, 0644);
    for (int i = 0; i < 200; ++i) pwrite(fd, p, 4096, i * 4096L);   /* 200 blocks of a5 */
    ftruncate(fd, 0);
    pwrite(fd, p, 4096, 100 * 4096L);                               /* write beyond the end */
    bad += zero(fd, 50, "write beyond end");
    bad += zero(fd, 99, "write beyond end");
    ftruncate(fd, 10 * 4096L);
    ftruncate(fd, 150 * 4096L);                                     /* grow by truncate */
    bad += zero(fd, 20, "grow"); bad += zero(fd, 100, "grow"); bad += zero(fd, 149, "grow");
    ftruncate(fd, 5 * 4096L + 100);                                 /* cut inside a block, then grow */
    ftruncate(fd, 8 * 4096L);
    ssize_t r = pread(fd, b, 4096, 5 * 4096L);
    if (r != 4096 || memcmp(b + 100, z, 3996)) { printf("HOLES FAIL tail of the cut block\n"); ++bad; }
    bad += zero(fd, 6, "after cut");
    int fd2 = open(path, O_RDWR);                                   /* the same through a second descriptor */
    pwrite(fd, p, 4096, 0); ftruncate(fd2, 0); pwrite(fd2, p, 4096, 3 * 4096L);
    bad += zero(fd, 1, "second descriptor"); bad += zero(fd2, 2, "second descriptor");
    close(fd2); close(fd); unlink(path);
    puts(bad ? "HOLES DONE with failures" : "HOLES PASS");
    return bad != 0;
}
