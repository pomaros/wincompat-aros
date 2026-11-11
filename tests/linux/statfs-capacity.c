/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Read-only Linux disk-capacity and statfs error checks. */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/statfs.h>
#include <sys/syscall.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) { printf("STATFS_CAPACITY FAIL line=%d errno=%d\n",__LINE__,errno); return 1; } } while (0)
int main(void)
{
    struct statfs by_path, by_fd;
    CHECK(!statfs("/", &by_path));
    int fd=open("/",O_RDONLY|O_DIRECTORY);CHECK(fd>=0);
    CHECK(!fstatfs(fd,&by_fd));CHECK(!close(fd));
    CHECK(by_path.f_bsize>0 && by_path.f_blocks>0 && by_path.f_bfree<=by_path.f_blocks && by_path.f_bavail<=by_path.f_bfree);
    CHECK(by_fd.f_bsize==by_path.f_bsize && by_fd.f_blocks==by_path.f_blocks);
    errno=0;CHECK(fstatfs(-1,&by_fd)==-1 && errno==EBADF);
    errno=0;CHECK(statfs("/statfs-probe-path-does-not-exist",&by_fd)==-1 && errno==ENOENT);
    errno=0;CHECK(statfs("",&by_fd)==-1 && errno==ENOENT);
    errno=0;CHECK(syscall(SYS_statfs,"/",(void *)(uintptr_t)1)==-1 && errno==EFAULT);
    printf("STATFS_CAPACITY PASS type=%lx unit=%lu blocks=%llu free=%llu available=%llu total_bytes=%llu\n",
        (unsigned long)by_path.f_type,(unsigned long)by_path.f_bsize,
        (unsigned long long)by_path.f_blocks,(unsigned long long)by_path.f_bfree,
        (unsigned long long)by_path.f_bavail,(unsigned long long)by_path.f_bsize*by_path.f_blocks);
    return 0;
}
