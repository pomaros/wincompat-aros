/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <sys/resource.h>
#include <sys/eventfd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FD_LIMITS FAIL line=%d errno=%d %s\n",__LINE__,errno,#x); return 1; } } while (0)
int main(int argc, char **argv)
{
    if (argc > 1) {
        CHECK(fcntl(8191,F_GETFD)==0);
        errno=0;CHECK(fcntl(8190,F_GETFD)==-1 && errno==EBADF);
        struct rlimit lim;CHECK(getrlimit(RLIMIT_NOFILE,&lim)==0 && lim.rlim_cur==16384);
        return 0;
    }
    struct rlimit original, lim;
    CHECK(getrlimit(RLIMIT_NOFILE,&original)==0 && original.rlim_max>=16384);
    lim=original;lim.rlim_cur=16384;CHECK(setrlimit(RLIMIT_NOFILE,&lim)==0);
    int fds[1600];
    for (unsigned i=0;i<1600;++i) { fds[i]=eventfd(i,EFD_CLOEXEC);CHECK(fds[i]>=0); }
    CHECK(fds[1599]>1024);
    CHECK(dup3(fds[1599],8191,0)==8191 && dup3(fds[1599],8190,O_CLOEXEC)==8190);
    unsigned long long value=0;CHECK(read(8191,&value,8)==8 && value==1599);
    value=987;CHECK(write(8190,&value,8)==8 && read(fds[1599],&value,8)==8 && value==987);
    struct stat st;CHECK(fstat(8191,&st)==0);
    char path[128];CHECK(readlink("/proc/self/fd/8191",path,sizeof(path))>0);
    DIR *dir=opendir("/proc/self/fd");CHECK(dir);struct dirent *entry;int found=0;
    while ((entry=readdir(dir))) if (!strcmp(entry->d_name,"8191")) found=1;
    CHECK(closedir(dir)==0 && found);
    int root=open("/",O_RDONLY|O_DIRECTORY);CHECK(root>=0 && dup3(root,12288,O_CLOEXEC)==12288);close(root);
    int null=openat(12288,"dev/null",O_RDONLY);CHECK(null>=0);close(null);
    lim.rlim_cur=32;CHECK(setrlimit(RLIMIT_NOFILE,&lim)==0 && fcntl(8191,F_GETFD)==0);
    errno=0;CHECK(eventfd(0,0)==-1 && errno==EMFILE);
    close(fds[12]);CHECK(eventfd(0,EFD_CLOEXEC)==fds[12]);
    lim.rlim_cur=16384;CHECK(prlimit(0,RLIMIT_NOFILE,&lim,NULL)==0);
    struct rlimit bad=lim;bad.rlim_cur=bad.rlim_max+1;
    errno=0;CHECK(setrlimit(RLIMIT_NOFILE,&bad)==-1 && errno==EINVAL);
    pid_t child=fork();CHECK(child>=0);
    if (!child) { execl(argv[0],argv[0],"--exec-child",NULL);_exit(9); }
    int status;CHECK(waitpid(child,&status,0)==child && WIFEXITED(status) && !WEXITSTATUS(status));
    CHECK(fcntl(8190,F_GETFD)==FD_CLOEXEC);
    for (unsigned i=0;i<1600;++i) close(fds[i]);
    close(8190);close(8191);close(12288);
    CHECK(setrlimit(RLIMIT_NOFILE,&original)==0);
    puts("FD_LIMITS PASS open=1600 high=12288 rlimit proc openat fork exec cloexec cleanup");
    return 0;
}
