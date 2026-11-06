/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * rename(2) cases a Windows program reaches through Wine's
 * FileRenameInformation: a closed file, a file still open (and mapped),
 * over an existing target, and renameat2 RENAME_NOREPLACE. Prints one
 * RENAMETEST line per case and RENAMETEST PASS when all succeed. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <dirent.h>

static int fails;
static void check(const char *what, int rc)
{
    printf("RENAMETEST %s: %s\n", what, rc ? strerror(errno) : "ok");
    if (rc) ++fails;
}
static void make(const char *p, const char *text)
{
    int fd = open(p, O_CREAT | O_TRUNC | O_WRONLY, 0644);
    write(fd, text, strlen(text)); close(fd);
}

int main(void)
{
    const char *d = "/tmp/../home/aros/renametest";
    mkdir(d, 0755);
    chdir(d);
    unlink("a"); unlink("b"); unlink("c"); unlink("d"); unlink("e"); unlink("f");
    make("a", "a");
    check("closed file", rename("a", "b"));
    int fd = open("b", O_RDWR);
    int fd2 = open("b", O_RDONLY);
    printf("RENAMETEST second open of a file open for writing: %s\n", fd2 < 0 ? strerror(errno) : "ok");
    if (fd2 < 0) ++fails;
    check("open file", rename("b", "c"));
    char ch = 0;
    printf("RENAMETEST read through the second handle after rename: %s\n", pread(fd2, &ch, 1, 0) == 1 && ch == 'a' ? "ok" : "FAILED");
    if (ch != 'a') ++fails;
    char *m = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    make("d", "d");
    check("open+mapped file over existing target", rename("c", "d"));
    make("e", "e");
    errno = 0;
    long r = syscall(SYS_renameat2, AT_FDCWD, "d", AT_FDCWD, "e", 1 /* RENAME_NOREPLACE */);
    printf("RENAMETEST noreplace over existing: %s (expected File exists)\n", r ? strerror(errno) : "ok");
    if (!r || errno != EEXIST) ++fails;
    check("renameat2 noreplace to new name", syscall(SYS_renameat2, AT_FDCWD, "d", AT_FDCWD, "f", 1));
    struct stat st;
    check("stat renamed", stat("f", &st));
    printf("RENAMETEST after: d %s, f %s\n", access("d", F_OK) ? "absent" : "present", access("f", F_OK) ? "absent" : "present");
    check("fstat open handle", fstat(fd, &st));
    DIR *dir = opendir(".");
    for (struct dirent *e; dir && (e = readdir(dir));) printf("RENAMETEST entry %s\n", e->d_name);
    if (dir) closedir(dir);
    if (m != MAP_FAILED) munmap(m, 4096);
    close(fd);
    puts(fails ? "RENAMETEST FAIL" : "RENAMETEST PASS");
    return fails != 0;
}
