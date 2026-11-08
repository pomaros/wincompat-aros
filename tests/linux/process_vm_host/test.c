/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#define PAGE 4096ULL
struct mm { unsigned char data[32768];unsigned char rights[8]; };
struct proc {int pid,exiting,zombie;struct mm *mm;struct proc *next;};
struct thread {int tid,finished;struct proc *p;struct thread *all_next;};
struct call {struct proc *p;uint64_t w[8];};
static struct proc *procs;
static struct thread *all_threads;
static struct proc *proc_find(int pid){for(struct proc*p=procs;p;p=p->next)if(p->pid==pid)return p;return NULL;}
static int access_mm(struct mm*m,uint64_t a,size_t n,int write){if(a>sizeof(m->data)||n>sizeof(m->data)-a)return 0;while(n){size_t k=PAGE-(a&(PAGE-1));if(k>n)k=n;if(!(m->rights[a/PAGE]&(write?2:1)))return 0;a+=k;n-=k;}return 1;}
static int mm_read(struct mm*m,uint64_t a,void*b,size_t n){if(!access_mm(m,a,n,0))return 0;memcpy(b,m->data+a,n);return 1;}
static int mm_write(struct mm*m,uint64_t a,const void*b,size_t n){if(!access_mm(m,a,n,1))return 0;memcpy(m->data+a,b,n);return 1;}
#include "actual.inc"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static struct mm lm,rm;
static struct proc local={.pid=10,.mm=&lm},remote={.pid=20,.mm=&rm};
static struct thread thread={.tid=21,.p=&remote};
static struct call c;
static void vectors(uint64_t la,uint64_t ln,uint64_t ra,uint64_t rn){uint64_t l[2]={la,ln},r[2]={ra,rn};memcpy(lm.data,l,16);memcpy(lm.data+64,r,16);c=(struct call){.p=&local,.w={0,0,20,0,1,64,1,0}};}
int main(void){
 memset(lm.rights,3,8);memset(rm.rights,3,8);procs=&local;local.next=&remote;all_threads=&thread;
 for(unsigned i=0;i<sizeof(rm.data);++i)rm.data[i]=(unsigned char)(i*13+7);
 vectors(8192,8192,4090,8192);CHECK(sys_process_vm(&c,0)==8192);CHECK(!memcmp(lm.data+8192,rm.data+4090,8192));
 vectors(8192,8192,4090,8192);memset(lm.data+8192,0x72,8192);CHECK(sys_process_vm(&c,1)==8192);CHECK(!memcmp(lm.data+8192,rm.data+4090,8192));
 vectors(8192,8,4096,3);uint64_t r2[2]={4100,5};memcpy(lm.data+80,r2,16);c.w[6]=2;CHECK(sys_process_vm(&c,0)==8);CHECK(!memcmp(lm.data+8192,rm.data+4096,3));CHECK(!memcmp(lm.data+8195,rm.data+4100,5));
 vectors(8192,4,4096,4);c.w[2]=21;CHECK(sys_process_vm(&c,0)==4);thread.finished=1;CHECK(sys_process_vm(&c,0)==-3);thread.finished=0;
 vectors(8192,8192,4096,8192);rm.rights[2]=0;CHECK(sys_process_vm(&c,0)==4096);CHECK(!memcmp(lm.data+8192,rm.data+4096,4096));
 vectors(8192,4,8192,4);CHECK(sys_process_vm(&c,0)==-14);rm.rights[2]=1;CHECK(sys_process_vm(&c,1)==-14);rm.rights[2]=3;
 vectors(8192,4,8192,4);lm.rights[2]=1;CHECK(sys_process_vm(&c,0)==-14);CHECK(sys_process_vm(&c,1)==4);lm.rights[2]=0;CHECK(sys_process_vm(&c,1)==-14);lm.rights[2]=3;
 vectors(8192,4,8192,4);c.w[7]=1;CHECK(sys_process_vm(&c,0)==-22);c.w[7]=0;c.w[4]=1025;CHECK(sys_process_vm(&c,0)==-22);
 vectors(8192,4,8192,4);c.w[6]=1025;CHECK(sys_process_vm(&c,0)==-22);
 vectors(8192,4,8192,4);uint64_t overflow[2]={8192,UINT64_MAX};memcpy(lm.data,overflow,16);CHECK(sys_process_vm(&c,0)==-22);
 vectors(8192,4,8192,4);memcpy(lm.data+64,overflow,16);CHECK(sys_process_vm(&c,0)==-22);
 vectors(8192,4,8192,4);c.w[2]=999;CHECK(sys_process_vm(&c,0)==-3);c.w[2]=20;remote.zombie=1;CHECK(sys_process_vm(&c,0)==-3);remote.zombie=0;remote.exiting=1;CHECK(sys_process_vm(&c,0)==-3);remote.exiting=0;
 vectors(8192,0,8192,4);c.w[5]=UINT64_MAX;c.w[6]=1025;CHECK(sys_process_vm(&c,0)==0);
 vectors(8192,4,8192,0);c.w[2]=999;CHECK(sys_process_vm(&c,0)==0);
 vectors(8192,4,8192,4);c.w[3]=UINT64_MAX;CHECK(sys_process_vm(&c,0)==-14);
 vectors(8192,4,UINT64_MAX,4);CHECK(sys_process_vm(&c,0)==-14);
 puts("PROCESS_VM_HOST PASS");return 0;
}
