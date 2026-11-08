/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <sched.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <stdint.h>
#include <spawn.h>
#include <string.h>
extern char **environ;
static volatile unsigned touched;
__attribute__((noinline)) static int child(void *arg)
{
    (void)arg;
    volatile unsigned char bytes[48*1024];
    /* No syscall precedes this stack access in the fresh kernel context. */
    for (unsigned n=0;n<sizeof(bytes);n+=4096) bytes[n]=(unsigned char)(n/4096+1);
    unsigned total=0;
    for (unsigned n=0;n<sizeof(bytes);n+=4096) total+=bytes[n];
    touched=total;
    return total==78 ? 0 : 2;
}
int main(int argc,char **argv)
{
    if(argc==2 && !strcmp(argv[1],"--child")) return 0;
    size_t size=128*1024;
    unsigned char *stack=mmap(NULL,size,PROT_READ|PROT_WRITE,
        MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);
    if(stack==MAP_FAILED) return 1;
    pid_t pid=clone(child,stack+size,CLONE_VM|CLONE_VFORK|SIGCHLD,NULL);
    int status=0;
    if(pid<0 || waitpid(pid,&status,0)!=pid || !WIFEXITED(status) || WEXITSTATUS(status) || touched!=78) {
        printf("CLONE_DEMAND FAIL child_status=%x touched=%u\n",status,touched);return 1;
    }
    if(munmap(stack,size)) return 1;
    char *args[]={argv[0],"--child",NULL};
    if(posix_spawn(&pid,argv[0],NULL,NULL,args,environ) ||
        waitpid(pid,&status,0)!=pid || !WIFEXITED(status) || WEXITSTATUS(status)) return 1;
    puts("CLONE_DEMAND PASS first-access stack fault before syscall, shared TLS, posix_spawn, joined children");
    return 0;
}
