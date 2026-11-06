/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <stdio.h>
#include <stdint.h>
#include <sys/mman.h>
#include <time.h>
static double now(void) {struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
int main(void) {
 const size_t n=16*1024*1024; double t=now();
 unsigned char *p=mmap(0,n,3,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
 if(p==MAP_FAILED)return 1;
 for(size_t i=0;i<n;i+=4096)p[i]=(unsigned char)(i/4096);
 for(size_t i=0;i<n;i+=4096)if(p[i]!=(unsigned char)(i/4096))return 2;
 printf("RELEASE allocate-touch %.6f\n",now()-t);t=now();
 if(munmap(p,n))return 3;
 printf("RELEASE free-16MiB %.6f\n",now()-t);
 p=mmap(0,n,3,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);if(p==MAP_FAILED)return 4;
 for(size_t i=0;i<n;i+=4096)if(p[i])return 5;
 if(mprotect(p,n,PROT_READ)||mprotect(p,n,PROT_READ|PROT_WRITE))return 6;
 p[0]=71;p[n-1]=93;if(p[0]!=71||p[n-1]!=93||munmap(p,n))return 7;
 puts("RELEASE PASS zero-on-reuse and permission roundtrip");return 0;
}
