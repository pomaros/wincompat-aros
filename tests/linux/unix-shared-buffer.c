/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * Exercise the Unix descriptor handoff used by graphics clients: the
 * receiver maps a buffer and waits on an event after the sender closes
 * both descriptors and the receiver closes its own descriptor copies.
 */
#define _GNU_SOURCE
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#define WORDS 4096
#define BYTES (WORDS * sizeof(uint32_t))
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)

static void wait_readable(int fd)
{
    struct pollfd p = { .fd = fd, .events = POLLIN };
    CHECK(poll(&p, 1, 2000) == 1 && (p.revents & POLLIN));
}

static void transfer_fd(int socket, int *fd, int send)
{
    unsigned char tag = 'B';
    struct iovec iov = { .iov_base = &tag, .iov_len = 1 };
    union { struct cmsghdr align; unsigned char bytes[CMSG_SPACE(sizeof(int))]; } control = {0};
    struct msghdr msg = { .msg_iov = &iov, .msg_iovlen = 1,
                          .msg_control = control.bytes, .msg_controllen = sizeof(control.bytes) };
    struct cmsghdr *cmsg;
    if (send) {
        cmsg = CMSG_FIRSTHDR(&msg);
        cmsg->cmsg_len = CMSG_LEN(sizeof(int));
        cmsg->cmsg_level = SOL_SOCKET;
        cmsg->cmsg_type = SCM_RIGHTS;
        memcpy(CMSG_DATA(cmsg), fd, sizeof(*fd));
        CHECK(sendmsg(socket, &msg, 0) == 1);
        return;
    }
    wait_readable(socket);
    CHECK(recvmsg(socket, &msg, 0) == 1 && tag == 'B' && !(msg.msg_flags & MSG_CTRUNC));
    cmsg = CMSG_FIRSTHDR(&msg);
    CHECK(cmsg && cmsg->cmsg_len == CMSG_LEN(sizeof(int)) &&
          cmsg->cmsg_level == SOL_SOCKET && cmsg->cmsg_type == SCM_RIGHTS);
    memcpy(fd, CMSG_DATA(cmsg), sizeof(*fd));
    CHECK(*fd >= 0);
}

int main(void)
{
    int sockets[2];
    CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == 0);
    pid_t child = fork();
    CHECK(child >= 0);
    if (!child) {
        close(sockets[0]);
        int buffer, event;
        transfer_fd(sockets[1], &buffer, 0);
        transfer_fd(sockets[1], &event, 0);
        CHECK(lseek(buffer, 0, SEEK_END) == BYTES);
        uint32_t *words = mmap(NULL, BYTES, PROT_READ | PROT_WRITE, MAP_SHARED, buffer, 0);
        CHECK(words != MAP_FAILED && close(buffer) == 0);
        wait_readable(event);
        uint64_t count;
        CHECK(read(event, &count, sizeof(count)) == sizeof(count) && count == 1);
        CHECK(close(event) == 0);
        for (unsigned i = 0; i < WORDS; ++i) {
            CHECK(words[i] == (i ^ 0x13579bdf));
            words[i] ^= UINT32_MAX;
        }
        CHECK(munmap(words, BYTES) == 0);
        CHECK(write(sockets[1], "!", 1) == 1);
        _exit(0);
    }

    close(sockets[1]);
    int buffer = memfd_create("render-buffer", MFD_CLOEXEC);
    int event = eventfd(0, EFD_CLOEXEC);
    CHECK(buffer >= 0 && event >= 0 && ftruncate(buffer, BYTES) == 0);
    uint32_t *words = mmap(NULL, BYTES, PROT_READ | PROT_WRITE, MAP_SHARED, buffer, 0);
    CHECK(words != MAP_FAILED);
    transfer_fd(sockets[0], &buffer, 1);
    CHECK(close(buffer) == 0);
    transfer_fd(sockets[0], &event, 1);
    for (unsigned i = 0; i < WORDS; ++i)
        words[i] = i ^ 0x13579bdf;
    uint64_t count = 1;
    CHECK(write(event, &count, sizeof(count)) == sizeof(count) && close(event) == 0);
    wait_readable(sockets[0]);
    char reply;
    CHECK(read(sockets[0], &reply, 1) == 1 && reply == '!');
    int status;
    CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    for (unsigned i = 0; i < WORDS; ++i)
        CHECK(words[i] == ~(i ^ 0x13579bdfu));
    CHECK(munmap(words, BYTES) == 0 && close(sockets[0]) == 0);
    puts("UNIX_SHARED_BUFFER PASS words=4096");
}
