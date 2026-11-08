/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <sys/mman.h>
#include <signal.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdint.h>
#include <unistd.h>
static sigjmp_buf recovery;
static uintptr_t low, high;
static volatile sig_atomic_t on_stack, right_signal;
static void handler(int sig,siginfo_t *info,void *context)
{
    volatile char local=0;
    (void)context;
    on_stack=(uintptr_t)&local>=low && (uintptr_t)&local<high;
    right_signal=sig==SIGSEGV && info->si_code==SEGV_ACCERR;
    siglongjmp(recovery,1);
}
int main(void)
{
    size_t size=64*1024;
    void *stack=mmap(NULL,size,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);
    void *bad=mmap(NULL,4096,PROT_READ,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(stack==MAP_FAILED || bad==MAP_FAILED)return 1;
    /* Back the read-only page before the deliberately forbidden store. */
    if (*(volatile unsigned char *)bad != 0) return 1;
    low=(uintptr_t)stack;high=low+size;
    stack_t set={.ss_sp=stack,.ss_size=size,.ss_flags=0};
    if(sigaltstack(&set,NULL))return 2;
    struct sigaction act={.sa_sigaction=handler,.sa_flags=SA_SIGINFO|SA_ONSTACK};
    sigemptyset(&act.sa_mask);
    if(sigaction(SIGSEGV,&act,NULL))return 3;
    if(!sigsetjmp(recovery,1)){*(volatile unsigned char *)bad=1;return 4;}
    set.ss_flags=SS_DISABLE;
    if(!on_stack || !right_signal || sigaltstack(&set,NULL))return 5;
    if(munmap(stack,size) || munmap(bad,4096))return 6;
    puts("SIGALT_DEMAND PASS untouched alternate stack, synchronous fault, handler range and siglongjmp");
    return 0;
}
