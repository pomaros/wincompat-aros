/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * LinuxHost inherited device-buffer views, protections and SCM_RIGHTS. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

enum { PAGE_BYTES = 4096, SIZE = 81920, RW_FD = 7, RO_FD = 8 };
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "[LINUX-DMA] FAIL line=%d errno=%d\n", __LINE__, errno); return 1; } } while (0)

static int pass_descriptor(int sock, int fd)
{
    char marker = 'd';
    struct iovec io = { &marker, 1 };
    union { struct cmsghdr align; unsigned char bytes[CMSG_SPACE(sizeof(int))]; } control = {0};
    struct msghdr msg = { .msg_iov = &io, .msg_iovlen = 1,
        .msg_control = control.bytes, .msg_controllen = sizeof(control.bytes) };
    struct cmsghdr *c = CMSG_FIRSTHDR(&msg);
    c->cmsg_level = SOL_SOCKET;
    c->cmsg_type = SCM_RIGHTS;
    c->cmsg_len = CMSG_LEN(sizeof(int));
    memcpy(CMSG_DATA(c), &fd, sizeof(fd));
    return sendmsg(sock, &msg, 0) == 1;
}

static int receive_descriptor(int sock)
{
    char marker = 0;
    struct iovec io = { &marker, 1 };
    union { struct cmsghdr align; unsigned char bytes[CMSG_SPACE(sizeof(int))]; } control = {0};
    struct msghdr msg = { .msg_iov = &io, .msg_iovlen = 1,
        .msg_control = control.bytes, .msg_controllen = sizeof(control.bytes) };
    if (recvmsg(sock, &msg, 0) != 1 || marker != 'd') return -1;
    struct cmsghdr *c = CMSG_FIRSTHDR(&msg);
    if (!c || c->cmsg_level != SOL_SOCKET || c->cmsg_type != SCM_RIGHTS ||
        c->cmsg_len != CMSG_LEN(sizeof(int))) return -1;
    int fd;
    memcpy(&fd, CMSG_DATA(c), sizeof(fd));
    return fd;
}

int main(void)
{
    CHECK(lseek(RW_FD, 0, SEEK_END) == SIZE);
    CHECK(lseek(RW_FD, 0, SEEK_SET) == 0);
    CHECK(lseek(RW_FD, 1, SEEK_SET) == -1 && errno == EINVAL);
    CHECK(ftruncate(RW_FD, PAGE_BYTES) == -1 && errno == EINVAL);
    uint32_t *rw = mmap(NULL, SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, RW_FD, 0);
    CHECK(rw != MAP_FAILED);
    for (unsigned i = 0; i < SIZE/sizeof(*rw); ++i) CHECK(rw[i] == 3*i + 7);
    uint32_t *ro = mmap(NULL, PAGE_BYTES, PROT_NONE, MAP_SHARED, RO_FD, 65536);
    CHECK(ro != MAP_FAILED);
    CHECK(mprotect(ro, PAGE_BYTES, PROT_READ) == 0 && ro[0] == 3*65536/4 + 8);
    CHECK(mprotect(ro, PAGE_BYTES, PROT_READ | PROT_WRITE) == -1 && errno == EACCES);
    CHECK(mprotect(ro, PAGE_BYTES, PROT_READ | PROT_EXEC) == -1 && errno == EACCES);
    CHECK(mmap(ro, 2*PAGE_BYTES, PROT_READ, MAP_SHARED | MAP_FIXED, RO_FD, SIZE-PAGE_BYTES)
        == MAP_FAILED && errno == EINVAL && ro[0] == 3*65536/4 + 8);
    CHECK(close(RO_FD) == 0);
    CHECK(ro[1] == 3*(65536/4+1) + 8);
    CHECK(munmap(ro, PAGE_BYTES) == 0);

    int pipefd[2], socks[2];
    CHECK(pipe(pipefd) == 0 && socketpair(AF_UNIX, SOCK_STREAM, 0, socks) == 0);
    CHECK(mprotect((char *)rw + PAGE_BYTES, PAGE_BYTES, PROT_NONE) == 0);
    CHECK(munmap((char *)rw + 2*PAGE_BYTES, PAGE_BYTES) == 0);
    CHECK(write(pipefd[1], (char *)rw + PAGE_BYTES, 1) == -1 && errno == EFAULT);
    pid_t pid = fork();
    CHECK(pid >= 0);
    if (pid == 0) {
        CHECK(close(socks[0]) == 0 && close(RW_FD) == 0);
        CHECK(write(pipefd[1], (char *)rw + PAGE_BYTES, 1) == -1 && errno == EFAULT);
        int fd = receive_descriptor(socks[1]);
        CHECK(fd >= 0);
        uint32_t *last = mmap(NULL, PAGE_BYTES, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 65536);
        CHECK(last != MAP_FAILED && close(fd) == 0);
        CHECK(last[3] == 3*(65536/4+3) + 7);
        last[3] = 0x148c6421;
        CHECK(munmap(last, PAGE_BYTES) == 0);
        _exit(0);
    }
    CHECK(close(socks[1]) == 0 && pass_descriptor(socks[0], RW_FD) && close(RW_FD) == 0);
    int status = -1;
    CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK(rw[65536/4+3] == 0x148c6421 && rw[0] == 7);
    CHECK(mprotect((char *)rw + PAGE_BYTES, PAGE_BYTES, PROT_READ) == 0);
    CHECK(rw[PAGE_BYTES/4] == 3*PAGE_BYTES/4 + 7);
    CHECK(munmap(rw, SIZE) == 0);
    puts("[LINUX-DMA] PASS words=20480 offset=65536 fork=1 rights=1 readonly=1");
    return 0;
}
