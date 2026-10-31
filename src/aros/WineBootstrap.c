/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <proto/kernel.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <proto/exec.h>
#include <aros/debug.h>
#include <aros/apple/restricted.h>
#include "../pe/image.h"
APTR KernelBase;
extern const unsigned char WineBootstrap[],WineBootstrapEnd[],RawNtdll[],RawNtdllEnd[];
static const struct AROSRestrictedAPI *api;
static uint64_t domain;
static struct AROSRestrictedResult result;
static size_t image_bytes;
#define IMAGE_BASE UINT64_C(0x200000000)
#define CHECK(x) do { if(!(x)) { bug("[WCONBOOT] FAIL line=%d\n",__LINE__);abort(); } } while(0)
static uint32_t le32(const unsigned char *p) { return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }
static unsigned permissions(const struct wcon_pe *pe,uint32_t page)
{
    if(page<pe->headers_size) return 1;
    for(unsigned i=0;i<pe->sections;++i) {
        const unsigned char *s=pe->file+pe->section_offset+i*40;
        uint32_t va=le32(s+12),n=le32(s+8),raw=le32(s+16),flags=le32(s+36);
        if(raw>n)n=raw;
        if(page>=va && page-va<n) return (flags&0x20000000U)?5:(flags&0x80000000U)?3:1;
    }
    return 0;
}
static void *client(void *unused)
{
    (void)unused;CHECK(api->run_domain(domain,image_bytes,&result));return NULL;
}
int main(void)
{
    KernelBase=OpenResource((CONST_STRPTR)"kernel.resource");CHECK(KernelBase);
    intptr_t pointer=KrnGetSystemAttr(AROS_RESTRICTED_KATTR_API);CHECK(pointer && pointer!=-1);
    api=(const void *)pointer;CHECK(api->version==28 && api->size==sizeof(*api));
    struct wcon_pe pe;CHECK(wcon_pe_open(RawNtdll,RawNtdllEnd-RawNtdll,&pe)==WCON_PE_OK);
    unsigned char *image=malloc(pe.image_size);CHECK(image);
    CHECK(wcon_pe_materialize(&pe,image,pe.image_size,IMAGE_BASE)==WCON_PE_OK);
    struct wcon_pe_export entry;
    CHECK(wcon_pe_find_export(&pe,image,pe.image_size,"RtlCompareMemory",&entry)==WCON_PE_OK);
    CHECK(!entry.forwarder && permissions(&pe,entry.rva)==5);
    image_bytes=pe.image_size;
    domain=api->create_domain(WineBootstrap,WineBootstrapEnd-WineBootstrap,0);CHECK(domain);
    CHECK(api->reserve_memory(domain,IMAGE_BASE,pe.image_size));
    for(uint32_t page=0;page<pe.image_size;page+=4096) CHECK(api->commit_memory(domain,IMAGE_BASE+page,3));
    bug("[WCONBOOT] prepared bytes=%u entry=%lx\n",pe.image_size,(unsigned long)(IMAGE_BASE+entry.rva));
    pthread_t thread;CHECK(!pthread_create(&thread,NULL,client,NULL));
    size_t transferred=0;
    for(;;) {
        struct AROSRestrictedWork work;
        while(!api->take(&work)) KrnSwitch();
        uint64_t words[2];CHECK(work.length==256);memcpy(words,work.bytes,sizeof(words));
        if(words[0]==1) {
            CHECK(words[1]==transferred && transferred<pe.image_size);
            memcpy(work.bytes,image+transferred,256);transferred+=256;
            CHECK(api->complete(&work));
        } else {
            CHECK(words[0]==2 && transferred==pe.image_size);
            for(uint32_t page=0;page<pe.image_size;page+=4096)
                CHECK(api->protect_memory(domain,IMAGE_BASE+page,permissions(&pe,page)));
            memset(work.bytes,0,256);uint64_t target=IMAGE_BASE+entry.rva;memcpy(work.bytes,&target,sizeof(target));
            CHECK(api->complete(&work));break;
        }
    }
    CHECK(!pthread_join(thread,NULL));
    /* A managed domain that remains open does not export a bulk snapshot.
     * Both DLL return values were checked in the isolated payload; EXIT
     * returns the first via result.value, with every copied request drained. */
    CHECK(result.status==0 && result.drained && result.value==16);
    CHECK(result.replies==pe.image_size/256+1 && !result.rejected);
    CHECK(api->close_domain(domain)==1);free(image);
    struct AROSRestrictedLifetime life;api->lifetime(&life);
    CHECK(!life.live && !life.pending && !life.pages && !life.domains && !life.shared_objects && !life.waits && !life.timed_waits);
    bug("[WCONBOOT] PASS wine_ntdll_pe=1 relocated=1 compared=16 mismatch=7 retained_pages=0\n");
    return 0;
}
