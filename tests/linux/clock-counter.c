/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
extern int __aros_clock_gettime_fast(long,void *);
extern void __aros_clock_reply(long,long,const uint64_t *);
static unsigned checks,errors;
static volatile sig_atomic_t signalled,handler_clock_ok;
static pthread_t main_thread;
static uint64_t hz;
static uint64_t ticks(void){uint64_t n;__asm__ volatile("isb; mrs %0,cntvct_el0":"=r"(n)::"memory");return n;}
static uint64_t us(struct timespec t){return (uint64_t)t.tv_sec*1000000+t.tv_nsec/1000;}
static void check(int good,const char *name){checks++;if(!good){errors++;printf("FAIL %s errno=%d\n",name,errno);}}
static int raw(clockid_t id,struct timespec *t){return syscall(SYS_clock_gettime,id,t);}
static void handler(int signal){(void)signal;struct timespec t;handler_clock_ok=!clock_gettime(CLOCK_BOOTTIME,&t);signalled=1;}
static void *sender(void *unused){(void)unused;usleep(30000);return (void *)(uintptr_t)pthread_kill(main_thread,SIGUSR1);}

#ifndef CLOCK_PUBLIC_ONLY
static void *admission(void *unused)
{
    (void)unused;struct timespec t;uint64_t data[32]={0};
    syscall(SYS_getpid); /* register this fresh thread without warming a clock */
    int failed=__aros_clock_gettime_fast(CLOCK_MONOTONIC,&t)!=-1;
    data[8]=UINT64_C(0x41524f53434c4b31);data[9]=hz;data[10]=ticks();data[11]=1;data[12]=CLOCK_MONOTONIC;
    data[8]^=1;__aros_clock_reply(CLOCK_MONOTONIC,0,data);failed|=__aros_clock_gettime_fast(CLOCK_MONOTONIC,&t)!=-1;data[8]^=1;
    __aros_clock_reply(CLOCK_MONOTONIC,-EFAULT,data);failed|=__aros_clock_gettime_fast(CLOCK_MONOTONIC,&t)!=-1;
    data[9]=hz+1;__aros_clock_reply(CLOCK_MONOTONIC,0,data);failed|=__aros_clock_gettime_fast(CLOCK_MONOTONIC,&t)!=-1;data[9]=hz;
    data[12]=CLOCK_REALTIME;__aros_clock_reply(CLOCK_MONOTONIC,0,data);failed|=__aros_clock_gettime_fast(CLOCK_MONOTONIC,&t)!=-1;data[12]=CLOCK_MONOTONIC;
    data[13]=hz/100000+1;__aros_clock_reply(CLOCK_MONOTONIC,0,data);failed|=__aros_clock_gettime_fast(CLOCK_MONOTONIC,&t)!=-1;data[13]=0;
    data[10]=ticks()+hz*60;__aros_clock_reply(CLOCK_MONOTONIC,0,data);failed|=__aros_clock_gettime_fast(CLOCK_MONOTONIC,&t)!=-1;
    return (void *)(uintptr_t)failed;
}
#endif
int main(int argc,char **argv)
{
    __asm__ volatile("mrs %0,cntfrq_el0":"=r"(hz));
    if(argc==3&&!strcmp(argv[1],"--exec-child")){
        struct timespec t;int good=!clock_gettime(CLOCK_BOOTTIME,&t)&&us(t)>=strtoull(argv[2],0,10);
        printf("CLOCK_EXEC good=%d\n",good);return good?0:2;
    }
    check(hz>0&&hz<=UINT32_MAX,"counter frequency");
    errno=0;check(raw(CLOCK_MONOTONIC,0)==-1&&errno==EFAULT,"raw invalid pointer remains EFAULT");
    const clockid_t ids[]={CLOCK_MONOTONIC,CLOCK_BOOTTIME,CLOCK_MONOTONIC_RAW,CLOCK_MONOTONIC_COARSE,CLOCK_REALTIME,CLOCK_REALTIME_COARSE};
    for(unsigned i=0;i<sizeof(ids)/sizeof(*ids);i++){
        struct timespec before,t,after;check(!raw(ids[i],&before),"raw lower bound");uint64_t previous=us(before);int good=1;
        for(unsigned j=0;j<100;j++){
            if(clock_gettime(ids[i],&t)||t.tv_nsec<0||t.tv_nsec>=1000000000||us(t)<previous)good=0;
            previous=us(t);
        }
        check(good,"normalized monotonic clock reads");check(!raw(ids[i],&after)&&previous<=us(after),"raw upper bound");
    }
    struct timespec t,after;clock_gettime(CLOCK_BOOTTIME,&t);
    uint64_t start=ticks();int good=1;uint64_t previous=0;
    for(unsigned i=0;i<1000;i++){if(clock_gettime(CLOCK_BOOTTIME,&t)||us(t)<previous)good=0;previous=us(t);}
    uint64_t elapsed=ticks()-start;check(good,"benchmark monotonicity");
    printf("CLOCK_BENCH reads=1000 ticks=%llu hz=%llu us=%llu\n",(unsigned long long)elapsed,(unsigned long long)hz,(unsigned long long)(elapsed*1000000/hz));fflush(stdout);
    clock_gettime(CLOCK_MONOTONIC,&t);usleep(30000);clock_gettime(CLOCK_MONOTONIC,&after);
    check(us(after)>=us(t)+20000,"elapsed sleep across anchor refresh");
    pthread_t thread;void *returned=(void *)1;int rc;
#ifndef CLOCK_PUBLIC_ONLY
    rc=pthread_create(&thread,0,admission,0);check(!rc,"admission thread create");
    if(!rc){check(!pthread_join(thread,&returned)&&!returned,"malformed and future anchors rejected");}
#endif
    struct sigaction action={0};action.sa_handler=handler;sigemptyset(&action.sa_mask);check(!sigaction(SIGUSR1,&action,0),"signal handler");main_thread=pthread_self();
    rc=pthread_create(&thread,0,sender,0);check(!rc,"signal sender create");
    if(!rc){
        start=ticks();while(!signalled&&ticks()-start<hz*5)clock_gettime(CLOCK_BOOTTIME,&t);
        check(signalled&&handler_clock_ok,"busy clock loop services signal and nested clock");
        check(!pthread_join(thread,&returned)&&!returned,"signal sender joins");
    }
    clock_gettime(CLOCK_BOOTTIME,&t);uint64_t parent=us(t);pid_t child=fork();check(child>=0,"fork");
    if(!child){struct timespec now;_Exit(clock_gettime(CLOCK_BOOTTIME,&now)||us(now)<parent?3:0);}
    if(child>0){int status=0;check(waitpid(child,&status,0)==child&&WIFEXITED(status)&&!WEXITSTATUS(status),"fork child clock and exit");}
    char value[32];snprintf(value,sizeof(value),"%llu",(unsigned long long)parent);child=fork();check(child>=0,"exec fork");
    if(!child){execl(argv[0],argv[0],"--exec-child",value,(char *)0);_Exit(4);}
    if(child>0){int status=0;check(waitpid(child,&status,0)==child&&WIFEXITED(status)&&!WEXITSTATUS(status),"exec clock and exit");}
    printf("CLOCK_CHECKS checks=%u errors=%u\n",checks,errors);return errors?1:0;
}
