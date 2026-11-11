/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PAGE 4096ULL
#define STATE_CHUNK 4
#define ST_COMMITTED 0x80
#define ENOMEM_ 12
#define MS_COPIED 0
#define LOG(...) ((void)0)
#include "region.inc"
struct mm { uint64_t domain; struct region *regions; };
struct state_blocks { size_t n; unsigned char **block; };
static struct state_blocks *blocks_of(struct region *r) { return (struct state_blocks *)r->state; }
static uint64_t mm_stat[1];
static unsigned char bytes[3*PAGE], original[3*PAGE];
static unsigned protection[3], read_count, alloc_count, fail_read, fail_alloc;
static int read_page(uint64_t d, uint64_t a, void *out, size_t n) {
    assert(d == 1 && a >= PAGE && n == PAGE);
    unsigned page = a/PAGE-1; assert(page < 3 && (protection[page]&1));
    if (++read_count == fail_read) return 0;
    memcpy(out, bytes+page*PAGE, n); return 1;
}
static int protect(uint64_t d, uint64_t a, unsigned p) {
    assert(d == 1 && a >= PAGE && a/PAGE-1 < 3);
    protection[a/PAGE-1] = p; return 1;
}
static int reserve(uint64_t d, uint64_t a, uint64_t n) { (void)d; (void)a; (void)n; abort(); }
static int commit(uint64_t d, uint64_t a, unsigned p) { (void)d; (void)a; (void)p; abort(); }
static int write_page(uint64_t d, uint64_t a, const void *p, size_t n) { (void)d; (void)a; (void)p; (void)n; abort(); }
static struct { int (*read_domain)(uint64_t,uint64_t,void *,size_t); int (*protect_memory)(uint64_t,uint64_t,unsigned); int (*reserve_memory)(uint64_t,uint64_t,uint64_t); int (*commit_memory)(uint64_t,uint64_t,unsigned); int (*write_domain)(uint64_t,uint64_t,const void *,size_t); } ops={read_page,protect,reserve,commit,write_page}, *api=&ops;
static void region_unlink(struct mm *m, struct region *r) { (void)m; (void)r; abort(); }
static void release_region(struct mm *m, struct region *r) { (void)m; (void)r; abort(); }
static void region_insert(struct mm *m, struct region *r) { (void)m; (void)r; abort(); }
static struct region *find(struct mm *m, uint64_t a) { (void)m; (void)a; abort(); }
static int set_state(struct region *r, uint64_t p, unsigned char s) { (void)r; (void)p; (void)s; abort(); }
static int commit_page(struct mm *m, struct region *r, uint64_t a, int p) { (void)m; (void)r; (void)a; (void)p; abort(); }
static void *backup_malloc(size_t n) { if (++alloc_count == fail_alloc) return NULL; return malloc(n); }
#define malloc backup_malloc
#include "actual.inc"
#undef malloc
int main(void) {
    for (unsigned prot=0; prot<4; ++prot) for (unsigned failure=0; failure<4; ++failure) {
        unsigned char state[STATE_CHUNK] = {ST_COMMITTED|prot, ST_COMMITTED|prot, ST_COMMITTED|prot, 0};
        unsigned char *chunks[] = {state}; struct state_blocks blocks={1,chunks};
        struct region r={.start=PAGE,.len=3*PAGE,.state=(unsigned char *)&blocks}; struct mm mm={.domain=1,.regions=&r};
        for(unsigned i=0;i<sizeof(bytes);++i) bytes[i]=original[i]=(unsigned char)(i*17+11);
        for(unsigned i=0;i<3;++i) protection[i]=kprot(prot);
        read_count=alloc_count=0; fail_alloc=failure<2 ? failure+1 : 0; fail_read=failure>=2 ? failure-1 : 0;
        assert(split_private(&mm,&r,2*PAGE,3*PAGE)==-ENOMEM_);
        assert(mm.regions==&r && r.start==PAGE && r.len==3*PAGE && !memcmp(bytes,original,sizeof(bytes)));
        for(unsigned i=0;i<3;++i) assert(protection[i]==kprot(prot));
    }
    puts("PASS 16 backup allocation/read failures preserve original bytes, mapping and permissions");
}
