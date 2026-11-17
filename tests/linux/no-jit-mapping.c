/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Run on a kernel that reports JIT mode NONE. A denied fixed mapping must
 * leave existing data intact and a denied mprotect must leave the page usable. */
#include <sys/mman.h>
#include <errno.h>
#include <stdio.h>
#include <unistd.h>

int main(void)
{
    size_t page = (size_t)sysconf(_SC_PAGESIZE);
    size_t length = 32 * page;
    int rw = PROT_READ | PROT_WRITE, rwx = rw | PROT_EXEC;
    int flags = MAP_PRIVATE | MAP_ANONYMOUS;
    unsigned char *data = mmap(NULL, length, rw, flags, -1, 0);
    if (data == MAP_FAILED) return 2;
    data[0] = 73;
    /* Outside the fault-ahead window of the write to the first page. */
    int protect_error = mprotect(data + 16 * page, page, rwx) < 0 ? errno : 0;
    int writable = 0;
    if (protect_error == EACCES) {
        data[16 * page] = 41;
        writable = data[16 * page] == 41;
    }
    void *mapping = mmap(NULL, page, rwx, flags, -1, 0);
    int map_error = mapping == MAP_FAILED ? errno : 0;
    if (mapping != MAP_FAILED && munmap(mapping, page)) return 3;
    mapping = mmap(data, page, rwx, flags | MAP_FIXED, -1, 0);
    int fixed_error = mapping == MAP_FAILED ? errno : 0;
    int kept = mapping == MAP_FAILED && data[0] == 73;
    int cleanup = munmap(data, length);
    printf("WX policy mprotect_errno=%d mmap_errno=%d fixed_errno=%d data_kept=%d rw_kept=%d cleanup=%d\n",
        protect_error, map_error, fixed_error, kept, writable, cleanup);
    return protect_error != EACCES || map_error != EACCES || fixed_error != EACCES
        || !kept || !writable || cleanup != 0;
}
