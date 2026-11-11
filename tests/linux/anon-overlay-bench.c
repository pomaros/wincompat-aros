/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <sys/mman.h>
#include <unistd.h>
#include <stdio.h>
#include <stdint.h>
#include <time.h>
#include <string.h>
static uint64_t now_us(void) {
    struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t)) return 0;
    return (uint64_t)t.tv_sec*1000000+t.tv_nsec/1000;
}
int main(void) {
    enum {P=4096,N=4096};
    setvbuf(stdout,NULL,_IONBF,0);
    int fd=memfd_create("overlay-bench",MFD_CLOEXEC);
    unsigned char file[P];memset(file,0x5a,sizeof(file));
    if(fd<0 || ftruncate(fd,P) || pwrite(fd,file,P,0)!=P) return 2;
    for(unsigned round=0;round<3;++round) {
        unsigned char *p=mmap(NULL,(size_t)N*P,3,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
        if(p==MAP_FAILED) return 3;
        for(unsigned i=0;i<N;++i) {p[(size_t)i*P]=(unsigned char)i;p[(size_t)i*P+P-1]=(unsigned char)(i+17);}
        unsigned positions[]={N/2,N/4,3*N/4};
        for(unsigned cut=0;cut<3;++cut) {
            uint64_t start=now_us();
            if(mmap(p+(size_t)positions[cut]*P,P,PROT_READ,MAP_SHARED|MAP_FIXED,fd,0)!=p+(size_t)positions[cut]*P) return 4;
            uint64_t elapsed=now_us()-start;
            for(unsigned i=0;i<N;++i) {
                int overlaid=0;for(unsigned j=0;j<=cut;++j) overlaid|=i==positions[j];
                if(p[(size_t)i*P]!=(overlaid?0x5a:(unsigned char)i) || p[(size_t)i*P+P-1]!=(overlaid?0x5a:(unsigned char)(i+17))) return 5;
            }
            printf("OVERLAY_BENCH round=%u cut=%u retained_bytes=%u overlay_us=%llu markers=1\n",round,cut,(N-1)*P,(unsigned long long)elapsed);
        }
        unsigned char changed=0x6b;
        if(pwrite(fd,&changed,1,0)!=1) return 6;
        for(unsigned j=0;j<3;++j) if(p[(size_t)positions[j]*P]!=changed) return 7;
        if(pwrite(fd,file,P,0)!=P || munmap(p,(size_t)N*P)) return 8;
    }
    if(close(fd)) return 9;
    puts("OVERLAY_BENCH cases=9 PASS shared_coherence=1");return 0;
}
