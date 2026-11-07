/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _POSIX_C_SOURCE 200809L
#include <time.h>
#include <stdint.h>
#include <stdio.h>
#include <signal.h>
#include <setjmp.h>
#include <inttypes.h>
static sigjmp_buf trap;
static void unavailable(int signal) { (void)signal;siglongjmp(trap,1); }
static uint64_t counter(void) { uint64_t v;__asm__ volatile("isb; mrs %0,cntvct_el0":"=r"(v)::"memory");return v; }
static uint64_t ns(uint64_t v,uint64_t f) { return v/f*UINT64_C(1000000000)+(v%f)*UINT64_C(1000000000)/f; }
int main(void) {
 struct sigaction action={0};action.sa_handler=unavailable;sigemptyset(&action.sa_mask);if(sigaction(SIGILL,&action,0))return 2;
 if(sigsetjmp(trap,1)){puts("COUNTER unavailable SIGILL");return 3;}
 uint64_t f;__asm__ volatile("mrs %0,cntfrq_el0":"=r"(f));if(!f || f>UINT32_MAX)return 4;
 int64_t lower=INT64_MIN,upper=INT64_MAX;struct timespec t;
 for(unsigned i=0;i<32;++i) {
  uint64_t a=counter();if(clock_gettime(CLOCK_MONOTONIC,&t))return 5;uint64_t z=counter();
  int64_t n=(int64_t)t.tv_sec*1000000000+t.tv_nsec;
  int64_t lo=n-(int64_t)ns(z,f)-1000,hi=n-(int64_t)ns(a,f)+1000;
  if(lo>lower)lower=lo;if(hi<upper)upper=hi;
 }
 uint64_t begin=counter();for(unsigned i=0;i<2000;++i)if(clock_gettime(CLOCK_MONOTONIC,&t))return 6;uint64_t slow=counter()-begin;
 volatile uint64_t sink=0;begin=counter();for(unsigned i=0;i<2000;++i)sink^=counter();uint64_t fast=counter()-begin;
 printf("COUNTER frequency=%" PRIu64 " samples=32 offset_lower_ns=%" PRId64 " offset_upper_ns=%" PRId64 "\n",f,lower,upper);
 printf("COUNTER calls=2000 syscall_ns=%" PRIu64 " counter_ns=%" PRIu64 " sink=%" PRIu64 "\n",ns(slow,f),ns(fast,f),sink);
 puts("COUNTER measured; no clock fast path installed");return 0;
}
