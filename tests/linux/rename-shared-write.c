/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

int main(void)
{
    const char *a = "/home/aros/rename-shared-a.bin";
    const char *b = "/home/aros/rename-shared-b.bin";
    unlink(a); unlink(b);
    int rw = open(a, O_CREAT | O_TRUNC | O_RDWR, 0600);
    if (rw < 0 || ftruncate(rw, 131072)) return 1;
    unsigned char *p = mmap(NULL, 131072, PROT_READ | PROT_WRITE, MAP_SHARED, rw, 0);
    int ro = open(a, O_RDONLY);
    if (p == MAP_FAILED || ro < 0 || rename(a, b)) return 2;
    p[123] = 0xa7; p[131071] = 0x5a;
    if (msync(p, 131072, MS_SYNC) || fsync(rw)) { perror("rename mapped sync"); return 3; }
    if (pwrite(rw, "Z", 1, 25) != 1) return 4;
    unsigned char value;
    if (pread(ro, &value, 1, 25) != 1 || value != 'Z') return 5;
    if (munmap(p, 131072) || close(ro) || close(rw)) return 6;
    ro = open(b, O_RDONLY);
    if (ro < 0 || pread(ro, &value, 1, 123) != 1 || value != 0xa7 ||
        pread(ro, &value, 1, 131071) != 1 || value != 0x5a) return 7;
    close(ro); unlink(b);
    puts("RENAME-SHARED PASS writable mapped backing survives rename with readonly alias");
    return 0;
}
