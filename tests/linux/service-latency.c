/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include <sys/syscall.h>
static uint64_t now(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (uint64_t)t.tv_sec*1000000000+t.tv_nsec;}
int main(void){
 long expected=syscall(SYS_getpid);if(expected<=0)return 1;
 uint64_t start=now();if(!start)return 2;
 printf("SERVICE_LATENCY START pid=%ld calls=65536\n",expected);fflush(stdout);
 for(unsigned round=0;round<16;round++){
  uint64_t begin=now();
  for(unsigned i=0;i<4096;i++)if(syscall(SYS_getpid)!=expected)return 3;
  uint64_t end=now();if(end<begin)return 4;
  printf("SERVICE_LATENCY round=%u calls=4096 elapsed_us=%llu\n",round,(unsigned long long)((end-begin)/1000));fflush(stdout);
 }
 printf("SERVICE_LATENCY PASS calls=65536 elapsed_us=%llu\n",(unsigned long long)((now()-start)/1000));return 0;
}
