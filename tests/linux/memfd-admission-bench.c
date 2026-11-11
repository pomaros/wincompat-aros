/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <stdint.h>
#include <stdio.h>
static uint64_t now(void) { struct timespec t; if(clock_gettime(CLOCK_MONOTONIC,&t))_exit(2);return (uint64_t)t.tv_sec*1000000+t.tv_nsec/1000; }
int main(void)
{
    setvbuf(stdout,NULL,_IONBF,0);
    int fd=memfd_create("admission",MFD_CLOEXEC);
    if(fd<0 || ftruncate(fd,16384*4096))return 3;
    unsigned char first=0x35,last=0x79;
    if(pwrite(fd,&first,1,0)!=1)return 4;
    for(unsigned pages=1024;pages<=16384;pages*=4) {
        size_t length=(size_t)pages*4096;
        if(pwrite(fd,&last,1,length-1)!=1)return 5;
        for(unsigned round=0;round<3;++round) {
            uint64_t start=now();
            volatile unsigned char *view=mmap(NULL,length,PROT_READ,MAP_PRIVATE,fd,0);
            uint64_t mapped=now();
            if(view==MAP_FAILED)return 6;
            if(view[0]!=first || view[length-1]!=last)return 7;
            uint64_t checked=now();
            if(munmap((void *)view,length))return 8;
            printf("ADMISSION pages=%u round=%u map_us=%llu unmap_us=%llu markers=1\n",pages,round,(unsigned long long)(mapped-start),(unsigned long long)(now()-checked));
        }
    }
    if(close(fd))return 9;
    puts("ADMISSION cases=9 PASS");return 0;
}
