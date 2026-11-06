/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
#define P 4096
static unsigned char *alloc(size_t n) { return mmap(0,n,3,MAP_PRIVATE|MAP_ANONYMOUS,-1,0); }
int main(void)
{
    unsigned char *a=alloc(4*P),*b=alloc(4*P),*c=alloc(4*P);
    if(a==MAP_FAILED||b==MAP_FAILED||c==MAP_FAILED||b+4*P!=a||c+4*P!=b)return 1;
    a[0]=19;c[0]=37;
    if(munmap(b,4*P))return 2;
    unsigned char *d=alloc(2*P),*e=alloc(P),*f=alloc(P);
    if(d!=b+2*P||e!=b+P||f!=b)return 3;
    if(munmap(d,2*P)||munmap(e,P)||munmap(f,P))return 4;
    unsigned char *g=alloc(5*P);
    if(g==MAP_FAILED||g+5*P!=c||a[0]!=19||c[0]!=37)return 5;
    if(munmap(a,4*P)||munmap(c,4*P)||munmap(g,5*P))return 6;
    puts("MMAP-LAYOUT PASS descending placement, highest holes, oversized gaps, preserved neighbors");
    return 0;
}
