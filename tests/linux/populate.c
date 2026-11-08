/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <stdint.h>
#define CHECK(c) do{if(!(c)){printf("POPULATE FAIL line=%d errno=%d\n",__LINE__,errno);return 1;}}while(0)
#ifndef MADV_POPULATE_READ
#define MADV_POPULATE_READ 22
#define MADV_POPULATE_WRITE 23
#endif
int main(void)
{
    unsigned char *p=mmap(NULL,3*4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);
    CHECK(p!=MAP_FAILED); p[0]=42;
    CHECK(madvise(p,3*4096,MADV_POPULATE_WRITE)==0 && p[0]==42 && p[8192]==0);
    CHECK(mprotect(p+4096,4096,PROT_READ)==0);
    CHECK(madvise(p+4096,4096,MADV_POPULATE_WRITE)==-1 && errno==EFAULT);
    CHECK(madvise(p+4096,4096,MADV_POPULATE_READ)==0 && p[4096]==0);
    CHECK(madvise(p+1,4096,MADV_POPULATE_WRITE)==-1 && errno==EINVAL);
    CHECK(munmap(p+8192,4096)==0);
    CHECK(madvise(p+8192,4096,MADV_POPULATE_READ)==-1 && errno==ENOMEM);
    CHECK(munmap(p,8192)==0);
    int fd=memfd_create("populate-private",0); CHECK(fd>=0 && ftruncate(fd,8192)==0);
    unsigned char *shared=mmap(NULL,8192,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    unsigned char *copy=mmap(NULL,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE,fd,0);
    CHECK(shared!=MAP_FAILED && copy!=MAP_FAILED);shared[0]=0x5a;
    CHECK(madvise(copy,4096,MADV_POPULATE_WRITE)==0 && copy[0]==0x5a);
    shared[0]=0x6b; CHECK(copy[0]==0x5a); copy[0]=0x7c;CHECK(shared[0]==0x6b);
    CHECK(mprotect(shared+4096,4096,PROT_READ)==0);
    CHECK(madvise(shared,4096,MADV_POPULATE_WRITE)==0);
    CHECK(madvise(shared+4096,4096,MADV_POPULATE_WRITE)==-1 && errno==EFAULT);
    pid_t child=fork();CHECK(child>=0);
    if(!child) _exit(madvise(shared,8192,MADV_POPULATE_WRITE)!=-1 || errno!=EFAULT ||
        madvise(shared,8192,MADV_POPULATE_READ)!=0);
    int status;CHECK(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==0);
    CHECK(munmap(copy,4096)==0 && munmap(shared,8192)==0 && close(fd)==0);
    puts("POPULATE PASS preserved bytes, zero, readonly refusal, holes, alignment and private-file detachment");
    return 0;
}
