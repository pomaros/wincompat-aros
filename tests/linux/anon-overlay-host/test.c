/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PAGE 4096ULL
#define STATE_CHUNK 4ULL
#define ST_COMMITTED 0x80
#define ST_HOLE 0x20
#define ENOMEM_ 12
#define MS_DECOMMITTED 0
#include "region.inc"
struct mm { uint64_t domain; struct region *regions,*hit; };
static uint64_t mm_stat[1];
static unsigned allocations,fail_allocation,fail_decommit,fail_cut,decommits,cuts;
static unsigned char bytes[3*PAGE],original[3*PAGE];
static int decommit(uint64_t domain,uint64_t address)
{
    assert(domain==1 && address==2*PAGE);++decommits;
    if (fail_decommit) return 0;
    memset(bytes+PAGE,0,PAGE);return 1;
}
static int cut(uint64_t domain,uint64_t address,size_t length)
{
    assert(domain==1 && address==2*PAGE && length==PAGE && decommits==1);
    ++cuts;return !fail_cut;
}
static struct {int (*decommit_memory)(uint64_t,uint64_t);int (*cut_memory)(uint64_t,uint64_t,size_t);} ops={decommit,cut},*api=&ops;
static void *checked_calloc(size_t n,size_t size)
{
    if (++allocations==fail_allocation) return NULL;
    return calloc(n,size);
}
#define calloc checked_calloc
#include "actual.inc"
#undef calloc
int main(void)
{
    for (unsigned protection=0;protection<4;++protection) for (unsigned failure=0;failure<=10;++failure) {
        allocations=fail_allocation=fail_decommit=fail_cut=decommits=cuts=0;
        struct region *r=calloc(1,sizeof(*r));assert(r);r->start=PAGE;r->len=3*PAGE;r->lazy=1;r->lazy_prot=protection;
        for (unsigned i=0;i<3;++i) assert(set_state(r,i,ST_COMMITTED|protection));
        struct mm mm={.domain=1,.regions=r,.hit=r};
        for (size_t i=0;i<sizeof(bytes);++i) bytes[i]=original[i]=(unsigned char)(i*17+11);
        allocations=0;fail_allocation=failure<=8?failure:0;fail_decommit=failure==9;fail_cut=failure==10;
        long result=split_private(&mm,r,2*PAGE,3*PAGE);
        assert(!memcmp(bytes,original,PAGE) && !memcmp(bytes+2*PAGE,original+2*PAGE,PAGE));
        if (!failure) {
            assert(result==0 && decommits==1 && cuts==1 && !mm.hit);
            struct region *left=mm.regions,*right=left->next;
            assert(left->start==PAGE && left->len==PAGE && right && right->start==3*PAGE && right->len==PAGE && !right->next);
            assert(page_state(left,0)==(ST_COMMITTED|protection) && page_state(right,0)==(ST_COMMITTED|protection));
        } else {
            assert(result==-ENOMEM_ && mm.regions==r && mm.hit==r && !r->next && r->len==3*PAGE);
            assert(page_state(r,0)==(ST_COMMITTED|protection) && page_state(r,2)==(ST_COMMITTED|protection));
            if (failure<=8) assert(!decommits && !cuts && !memcmp(bytes,original,sizeof(bytes)));
            if (failure==9) assert(decommits==1 && !cuts && page_state(r,1)==(ST_COMMITTED|protection));
            if (failure==10) assert(cuts==1 && page_state(r,1)==ST_HOLE);
        }
        while (mm.regions) {r=mm.regions;mm.regions=r->next;free_state(r);free(r);}
    }
    puts("PASS 44 slice success/preallocation/decommit/cut cases preserve retained bytes and permissions");
}
