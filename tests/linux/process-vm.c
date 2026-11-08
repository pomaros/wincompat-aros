/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Actual parent/child address-space copies, rights and partial transfers. */
#define _GNU_SOURCE
#include <sys/uio.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <signal.h>
#include <poll.h>
#include <time.h>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"PROCESS_VM FAIL line=%d errno=%d: %s\n",__LINE__,errno,#x);result=1;goto done;}}while(0)
static int readable(int fd){struct pollfd p={fd,POLLIN,0};return poll(&p,1,15000)==1&&(p.revents&POLLIN);}
static uint64_t milliseconds(void){struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);return(uint64_t)ts.tv_sec*1000+ts.tv_nsec/1000000;}
int main(void)
{
    int ready[2],ack[2],result=0,status;pid_t child=-1;unsigned char *local=MAP_FAILED;
    if(pipe(ready)||pipe(ack))return 2;
    child=fork();if(child<0)return 3;
    if(!child){
        close(ready[0]);close(ack[1]);
        unsigned char *p=mmap(NULL,3*4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
        if(p==MAP_FAILED)_exit(10);
        for(unsigned i=0;i<3*4096;++i)p[i]=(unsigned char)(i*13+7);
        if(mprotect(p+4096,4096,PROT_NONE)||mprotect(p+8192,4096,PROT_READ))_exit(11);
        uintptr_t address=(uintptr_t)p;if(write(ready[1],&address,sizeof(address))!=sizeof(address))_exit(12);
        char flag;if(!readable(ack[0])||read(ack[0],&flag,1)!=1)_exit(13);
        for(unsigned i=0;i<4096;++i)if(p[i]!=0x72)_exit(14);
        for(unsigned i=8192;i<3*4096;++i)if(p[i]!=(unsigned char)(i*13+7))_exit(15);
        munmap(p,3*4096);_exit(0);
    }
    close(ready[1]);close(ack[0]);
    uintptr_t address=0;CHECK(readable(ready[0])&&read(ready[0],&address,sizeof(address))==sizeof(address));
    local=mmap(NULL,2*4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);CHECK(local!=MAP_FAILED);
    struct iovec l[3]={{local,3},{local+3,4093},{local+4096,4096}},r[3]={{(void*)address,4096},{(void*)(address+4096),4096},{(void*)(address+8192),4096}};
    CHECK(process_vm_readv(child,l,2,r,1,0)==4096);
    for(unsigned i=0;i<4096;++i)CHECK(local[i]==(unsigned char)(i*13+7));
    memset(local,0x99,8192);CHECK(process_vm_readv(child,l,3,r,2,0)==4096);CHECK(local[4096]==0x99);
    errno=0;CHECK(process_vm_readv(child,l,1,r+1,1,0)==-1&&errno==EFAULT);
    errno=0;CHECK(process_vm_writev(child,l,1,r+2,1,0)==-1&&errno==EFAULT);
    CHECK(mprotect(local,4096,PROT_READ)==0);errno=0;CHECK(process_vm_readv(child,l,1,r,1,0)==-1&&errno==EFAULT);CHECK(mprotect(local,4096,PROT_READ|PROT_WRITE)==0);
    errno=0;CHECK(process_vm_readv(child,l,1,r,1,1)==-1&&errno==EINVAL);
    errno=0;CHECK(process_vm_readv(child,l,1025,r,1,0)==-1&&errno==EINVAL);
    errno=0;CHECK(process_vm_readv(2147483647,l,1,r,1,0)==-1&&errno==ESRCH);
    struct iovec zero={0};CHECK(process_vm_readv(2147483647,&zero,1,(void*)1,1025,0)==0);
    memset(local,0x72,4096);CHECK(process_vm_writev(child,l,2,r,1,0)==4096);
    CHECK(write(ack[1],"x",1)==1);
    uint64_t end=milliseconds()+15000;pid_t waited;
    while((waited=waitpid(child,&status,WNOHANG))==0&&milliseconds()<end)usleep(1000);
    CHECK(waited==child);child=-1;CHECK(WIFEXITED(status)&&WEXITSTATUS(status)==0);
    puts("PROCESS_VM PASS read scatter write partial rights invalid flags missing peer child_verify");
done:
    if(child>0){kill(child,SIGKILL);waitpid(child,&status,0);}if(local!=MAP_FAILED)munmap(local,8192);
    close(ready[0]);close(ack[1]);return result;
}
