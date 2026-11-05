/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Linux personality smoke test: the facilities Wine's unix side relies on. */
#define _GNU_SOURCE
#include <dirent.h>
#include <fcntl.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++failures; } else printf("ok %s\n", #c); fflush(stdout); } while (0)

static void *worker(void *arg) { return (void *)((long)arg * 2); }
static sigjmp_buf jump;
static void on_segv(int sig, siginfo_t *si, void *uc) { (void)uc; (void)si; siglongjmp(jump, sig); }

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "child")) return 7;
    printf("hello from linux pid %d\n", getpid());
    pthread_t t; void *r;
    CHECK(!pthread_create(&t, NULL, worker, (void *)21) && !pthread_join(t, &r) && (long)r == 42);

    int p[2]; CHECK(!pipe(p));
    pid_t pid = fork();
    if (!pid) { write(p[1], "fork!", 5); _exit(3); }
    char b[16] = {0};
    CHECK(pid > 0 && read(p[0], b, 5) == 5 && !strcmp(b, "fork!"));
    int st; CHECK(waitpid(pid, &st, 0) == pid && WIFEXITED(st) && WEXITSTATUS(st) == 3);

    char *cargv[] = {argv[0], "child", NULL};
    CHECK(!posix_spawn(&pid, argv[0], NULL, NULL, cargv, environ));
    CHECK(waitpid(pid, &st, 0) == pid && WEXITSTATUS(st) == 7);

    int sv[2]; CHECK(!socketpair(AF_UNIX, SOCK_STREAM, 0, sv));
    char cbuf[CMSG_SPACE(sizeof(int))]; struct iovec io = {"x", 1};
    struct msghdr m = {.msg_iov = &io, .msg_iovlen = 1, .msg_control = cbuf, .msg_controllen = sizeof(cbuf)};
    struct cmsghdr *cm = CMSG_FIRSTHDR(&m); cm->cmsg_level = SOL_SOCKET; cm->cmsg_type = SCM_RIGHTS; cm->cmsg_len = CMSG_LEN(sizeof(int));
    memcpy(CMSG_DATA(cm), &p[1], sizeof(int));
    CHECK(sendmsg(sv[0], &m, 0) == 1);
    char rb[1]; struct iovec rio = {rb, 1}; char rc[CMSG_SPACE(sizeof(int))];
    struct msghdr rm = {.msg_iov = &rio, .msg_iovlen = 1, .msg_control = rc, .msg_controllen = sizeof(rc)};
    CHECK(recvmsg(sv[1], &rm, 0) == 1);
    int passed = -1; memcpy(&passed, CMSG_DATA(CMSG_FIRSTHDR(&rm)), sizeof(int));
    CHECK(passed >= 0 && write(passed, "pass", 4) == 4 && read(p[0], b, 4) == 4 && !memcmp(b, "pass", 4));

    int *shared = mmap(NULL, 65536, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    CHECK(shared != MAP_FAILED);
    *shared = 1;
    pid = fork();
    if (!pid) { *shared = 99; _exit(0); }
    waitpid(pid, &st, 0);
    CHECK(*shared == 99);

    int mfd = memfd_create("lx", 0); CHECK(mfd >= 0 && !ftruncate(mfd, 65536));
    int *a = mmap(NULL, 65536, PROT_READ | PROT_WRITE, MAP_SHARED, mfd, 0), *c = mmap(NULL, 65536, PROT_READ, MAP_SHARED, mfd, 0);
    CHECK(a != MAP_FAILED && c != MAP_FAILED);
    a[100] = 1234; CHECK(c[100] == 1234);

    /* wineserver session pattern: grow, map the new block at a page offset,
     * write through it; another process maps the 64 KiB-aligned range */
    {
        mkdir("/tmp/lxsess", 0700);
        int sf = open("/tmp/lxsess/tmpmap", O_RDWR | O_CREAT | O_EXCL, 0600);
        CHECK(sf >= 0 && !ftruncate(sf, 0x10000));
        unsigned char *b0 = mmap(NULL, 0x10000, PROT_READ | PROT_WRITE, MAP_SHARED, sf, 0);
        CHECK(b0 != MAP_FAILED); b0[0x100] = 0x11;
        CHECK(!ftruncate(sf, 0x18000));
        unsigned char *b1 = mmap(NULL, 0x8000, PROT_READ | PROT_WRITE, MAP_SHARED, sf, 0x10000);
        CHECK(b1 != MAP_FAILED); b1[0x200] = 0x22;
        CHECK(!ftruncate(sf, 0x24000));
        unsigned char *b2 = mmap(NULL, 0xc000, PROT_READ | PROT_WRITE, MAP_SHARED, sf, 0x18000);
        CHECK(b2 != MAP_FAILED); b2[0x300] = 0x33;
        pid_t q = fork();
        if (!q) {
            unsigned char *v = mmap(NULL, 0x24000 - 0x10000, PROT_READ, MAP_SHARED, sf, 0x10000);
            unsigned char *w0 = mmap(NULL, 0x10000, PROT_READ, MAP_SHARED, sf, 0);
            _exit(v != MAP_FAILED && w0 != MAP_FAILED && w0[0x100] == 0x11 && v[0x200] == 0x22 && v[0x8000 + 0x300] == 0x33 ? 0 : 1);
        }
        int qs; waitpid(q, &qs, 0);
        CHECK(WIFEXITED(qs) && WEXITSTATUS(qs) == 0);
    }
    struct sigaction sa = {.sa_sigaction = on_segv, .sa_flags = SA_SIGINFO};
    sigaction(SIGSEGV, &sa, NULL);
    int sig = sigsetjmp(jump, 1);
    if (!sig) { *(volatile int *)16 = 1; CHECK(0); }
    CHECK(sig == SIGSEGV);

    mkdir("/tmp/lxtest", 0700);
    int ls = socket(AF_UNIX, SOCK_STREAM, 0);
    struct sockaddr_un un = {.sun_family = AF_UNIX}; strcpy(un.sun_path, "/tmp/lxtest/socket");
    CHECK(!bind(ls, (void *)&un, sizeof(un)) && !listen(ls, 4));
    int cs = socket(AF_UNIX, SOCK_STREAM, 0);
    CHECK(!connect(cs, (void *)&un, sizeof(un)));
    int as = accept(ls, NULL, NULL);
    CHECK(as >= 0 && write(cs, "sock", 4) == 4 && read(as, b, 4) == 4);

    DIR *d = opendir("/usr/lib/wine"); int n = 0;
    if (d) { while (readdir(d)) ++n; closedir(d); }
    CHECK(n >= 5);
    char link[256] = {0};
    CHECK(readlink("/proc/self/exe", link, sizeof(link)) > 0);
    printf("exe %s\n", link);
    printf(failures ? "LXTEST FAIL %d\n" : "LXTEST PASS\n", failures);
    return failures ? 1 : 0;
}
