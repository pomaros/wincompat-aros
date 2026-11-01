/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "../../src/surface/store.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
static unsigned allocations,fail_alloc,presents;static unsigned char shown[64];
static void *allocate(void *p,size_t n){(void)p;if(fail_alloc)return NULL;void *v=malloc(n);if(v)++allocations;return v;}
static void deallocate(void *p,void *v){(void)p;assert(v && allocations);--allocations;free(v);}
static uint32_t authorize(void *p,uint64_t channel,uint32_t hwnd){(void)p;return channel==11 && hwnd==0x10028?0:0xc0000022u;}
static uint32_t present(void *p,uint64_t channel,uint32_t hwnd,const void *pixels,uint32_t w,uint32_t h,int32_t x,int32_t y)
{(void)p;assert(channel==11 && hwnd==0x10028 && w==3 && h==2 && x==-1 && y==2);memcpy(shown,pixels,24);++presents;return 0;}
static void put(unsigned char *p,uint64_t n){for(unsigned i=0;i<8;++i)p[i]=(unsigned char)(n>>(i*8));}
static uint64_t get(const unsigned char *p){uint64_t n=0;for(unsigned i=0;i<8;++i)n|=(uint64_t)p[i]<<(i*8);return n;}
static uint32_t request(struct wc_surface_store *s,uint64_t channel,unsigned action,uint64_t token,
 uint64_t a,uint64_t b,uint64_t c,uint64_t d,unsigned char p[256])
{memset(p,0,256);put(p,31);put(p+8,action);put(p+16,0x10028);put(p+24,token);put(p+32,a);put(p+40,b);put(p+48,c);put(p+56,d);return wc_surface_packet(s,channel,p);}
static uint64_t create(struct wc_surface_store *s)
{unsigned char p[256]={0};put(p,31);put(p+8,4);put(p+16,0x10028);put(p+24,3);put(p+32,2);put(p+40,(uint32_t)-1);put(p+48,2);assert(!wc_surface_packet(s,11,p));return get(p+8);}
static uint32_t data(struct wc_surface_store *s,uint64_t token,size_t offset,const void *data,size_t n)
{unsigned char p[256]={0};put(p,31);put(p+8,6);put(p+16,0x10028);put(p+24,token);put(p+32,offset);put(p+40,n);if(n<=208)memcpy(p+48,data,n);return wc_surface_packet(s,11,p);}
int main(void)
{
 struct wc_surface_store s={0};struct wc_surface_ops ops={NULL,allocate,deallocate,authorize,present};unsigned char p[256],pixels[24];
 for(unsigned i=0;i<24;++i)pixels[i]=(unsigned char)(3*i);
 assert(wc_surface_init(&s,&ops));uint64_t first=create(&s);assert(first && s.live==1 && s.bytes==24);
 assert(!wc_surface_present(&s,11,0x10028) && !presents);
 assert(request(&s,22,5,first,0,0,3,2,p)==0xc0000022u);
 assert(request(&s,11,5,first,0,0,4,2,p)==0xc000000du && !s.uploads);
 fail_alloc=1;assert(request(&s,11,5,first,0,0,3,2,p)==0xc0000017u && s.bytes==24);fail_alloc=0;
 assert(!request(&s,11,5,first,0,0,3,2,p) && s.uploads==1 && s.bytes==48);
 assert(request(&s,11,7,first,0,0,0,0,p)==0xc000000du && !presents);
 assert(data(&s,first,1,pixels,12)==0xc000000du);
 assert(!data(&s,first,0,pixels,13));assert(data(&s,first,13,pixels,12)==0xc000000du);
 assert(!data(&s,first,13,pixels+13,11));assert(!request(&s,11,7,first,0,0,0,0,p));
 assert(presents==1 && !memcmp(shown,pixels,24) && !s.uploads && s.bytes==24);
 unsigned char saved[24];memcpy(saved,shown,24);
 assert(!request(&s,11,5,first,1,0,3,1,p));assert(!data(&s,first,0,pixels,8));
 assert(!wc_surface_present(&s,11,0x10028) && !memcmp(shown,saved,24));
 assert(!request(&s,11,9,first,0,0,0,0,p) && !s.uploads && s.bytes==24);
 assert(!request(&s,11,5,first,1,0,3,1,p));assert(!data(&s,first,0,pixels,8));assert(!request(&s,11,7,first,0,0,0,0,p));
 assert(!memcmp(shown,saved,4) && !memcmp(shown+4,pixels,8) && !memcmp(shown+12,saved+12,12));
 uint64_t second=create(&s);unsigned before=presents;assert(second>first);
 assert(!request(&s,11,5,first,0,0,3,2,p));assert(!data(&s,first,0,pixels,24));assert(!request(&s,11,7,first,0,0,0,0,p) && presents==before);
 assert(request(&s,22,8,second,0,0,0,0,p)==0xc0000022u);
 assert(!request(&s,11,8,first,0,0,0,0,p) && s.live==1);
 assert(!request(&s,11,5,second,0,0,3,2,p));wc_surface_retire(&s,22,0x10028);assert(s.live==1);
 wc_surface_retire(&s,11,0x10028);assert(!s.live && !s.bytes && !s.uploads && !allocations);
 assert(!request(&s,11,8,second,0,0,0,0,p));
 assert(data(&s,second,0,pixels,24)==0xc0000008u);
 wc_surface_close(&s);puts("PASS surface store: transactional pixels, partial rows, generations, channels, bounds, failure preservation and complete rundown");
}
