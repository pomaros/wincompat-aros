/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#define PAGE 4096ULL
#define CHUNK 65536ULL
#define ENOMEM_ 12
#define LOG(...) ((void)0)
struct memfile { uint64_t size, nchunks, *obj; unsigned refs; };
#include "region.inc"
struct mm { uint64_t domain; struct region *regions; };
static unsigned calls, fail_at, releases;
static int admit(void) { return ++calls != fail_at; }
static int reserve(uint64_t d, uint64_t a, uint64_t n) { assert(d==1 && !(a%PAGE) && n && !(n%PAGE)); return admit(); }
static int attach(uint64_t d, uint64_t a, uint64_t o, uint64_t p) { assert(d==1 && !(a%PAGE) && o && p<16); return admit(); }
static int commit(uint64_t d, uint64_t a, unsigned p) { assert(d==1 && !(a%PAGE) && p<=3); return admit(); }
static int release(uint64_t d, uint64_t a) { assert(d==1 && !(a%PAGE)); ++releases; return 1; }
static struct { int (*reserve_memory)(uint64_t,uint64_t,uint64_t); int (*attach_shared_at)(uint64_t,uint64_t,uint64_t,uint64_t); int (*commit_shared)(uint64_t,uint64_t,unsigned); int (*release_memory)(uint64_t,uint64_t); } ops={reserve,attach,commit,release}, *api=&ops;
static int memfile_resize(struct memfile *m, uint64_t n) { (void)m; (void)n; abort(); }
static long mm_munmap(struct mm *mm, uint64_t a, uint64_t n) {
    struct region **p=&mm->regions;
    while (*p) { struct region *r=*p; if(r->start>=a && r->start<a+n) { *p=r->next; --r->mf->refs; release(mm->domain,r->start); free(r); } else p=&r->next; }
    return 0;
}
#include "actual.inc"
static void run(int private_file, unsigned fail) {
    const uint64_t base=0x10000000, bytes=CHUNK*64+PAGE;
    struct mm mm={.domain=1}; struct region **tail=&mm.regions;
    for(unsigned i=0;i<8192;++i) { *tail=calloc(1,sizeof(**tail)); assert(*tail); (*tail)->start=PAGE*(i+1); (*tail)->len=PAGE; tail=&(*tail)->next; }
    struct region after={.start=base+bytes+PAGE,.len=PAGE}; *tail=&after;
    uint64_t objects[66]; for(unsigned i=0;i<66;++i) objects[i]=i+1;
    struct memfile mf={.size=CHUNK*66,.nchunks=66,.obj=objects,.refs=1};
    calls=releases=0; fail_at=fail;
    clock_t start=clock(); long result=map_shared(&mm,base,bytes,3,&mf,PAGE,private_file);
    double seconds=(double)(clock()-start)/CLOCKS_PER_SEC;
    unsigned mapped=0, before=0; uint64_t cursor=base,last=0;
    for(struct region *r=mm.regions;r;r=r->next) {
        assert(r->start>=last); last=r->start+r->len;
        if(r->mf) { assert(r->mf==&mf && r->start==cursor && r->mf_off==PAGE+cursor-base && r->private_file==private_file && r->shared_prot==3); if(private_file) assert(r->len==PAGE); else assert(r->len<=CHUNK); cursor+=r->len; ++mapped; }
        else if(r!=&after) ++before;
    }
    assert(before==8192 && last==after.start+after.len);
    if(fail) { assert(result==-ENOMEM_ && !mapped && mf.refs==1); }
    else { assert(result==(long)base && cursor==base+bytes && mf.refs==mapped+1); printf("private=%d regions=%u seconds=%.6f\n",private_file,mapped,seconds); }
    mm_munmap(&mm,base,bytes); assert(mf.refs==1);
    while(mm.regions!=&after) { struct region *r=mm.regions; mm.regions=r->next; free(r); }
}
int main(void) { for(int p=0;p<2;++p) { run(p,0); for(unsigned f=1;f<=30;++f) run(p,f); } puts("PASS shared/private offsets, sorted neighbours and failed-map rollback"); }
