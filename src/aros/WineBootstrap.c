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
#ifdef WCON_WINE_VIRTUAL
#include "virtual.h"
#endif
APTR KernelBase;
extern const unsigned char WineBootstrap[],WineBootstrapEnd[],RawNtdll[],RawNtdllEnd[];
#ifdef WCON_WINE_DISPATCHER
extern const unsigned char __wine_aros_dispatcher[];
#endif
static const struct AROSRestrictedAPI *api;
static uint64_t domain;
static struct AROSRestrictedResult result;
static size_t image_bytes;
static int client_finished;
#ifdef WCON_WINE_VIRTUAL
static struct wine_aros_vm vm;
static int reserve_vm(void *p,uint64_t address,uint64_t bytes) { (void)p;return api->reserve_memory(domain,address,bytes); }
static int commit_vm(void *p,uint64_t address,unsigned access) { (void)p;return api->commit_memory(domain,address,access); }
static int decommit_vm(void *p,uint64_t address) { (void)p;return api->decommit_memory(domain,address); }
static int release_vm(void *p,uint64_t address) { (void)p;return api->release_memory(domain,address); }
#ifdef WCON_WINE_QUERY
#define NT_REQUESTS 26
#elif defined(WCON_WINE_HEAP)
#define NT_REQUESTS 24
#else
#define NT_REQUESTS 21
#endif
#else
#define NT_REQUESTS 17
#endif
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
    (void)unused;CHECK(api->run_domain(domain,image_bytes,&result));
    __atomic_store_n(&client_finished,1,__ATOMIC_RELEASE);return NULL;
}
int main(void)
{
    KernelBase=OpenResource((CONST_STRPTR)"kernel.resource");CHECK(KernelBase);
    intptr_t pointer=KrnGetSystemAttr(AROS_RESTRICTED_KATTR_API);CHECK(pointer && pointer!=-1);
    api=(const void *)pointer;CHECK((api->version==28 || api->version==29 || api->version==30 || api->version==31) && api->size==sizeof(*api));
    struct wcon_pe pe;CHECK(wcon_pe_open(RawNtdll,RawNtdllEnd-RawNtdll,&pe)==WCON_PE_OK);
    unsigned char *image=malloc(pe.image_size);CHECK(image);
    CHECK(wcon_pe_materialize(&pe,image,pe.image_size,IMAGE_BASE)==WCON_PE_OK);
    struct wcon_pe_export entry;
    CHECK(wcon_pe_find_export(&pe,image,pe.image_size,"RtlCompareMemory",&entry)==WCON_PE_OK);
    CHECK(!entry.forwarder && permissions(&pe,entry.rva)==5);
#ifdef WCON_WINE_DISPATCHER
    struct wcon_pe_export dispatcher,ntyield;
    CHECK(wcon_pe_find_export(&pe,image,pe.image_size,"__wine_syscall_dispatcher",&dispatcher)==WCON_PE_OK);
    CHECK(!dispatcher.forwarder && permissions(&pe,dispatcher.rva)==3 && dispatcher.rva<=pe.image_size-8);
    CHECK(wcon_pe_find_export(&pe,image,pe.image_size,"NtYieldExecution",&ntyield)==WCON_PE_OK);
    CHECK(!ntyield.forwarder && permissions(&pe,ntyield.rva)==5);
    uint64_t dispatcher_va=UINT64_C(0x400000000)+(__wine_aros_dispatcher-WineBootstrap);
    memcpy(image+dispatcher.rva,&dispatcher_va,8);
    unsigned nt_requests=0;
#endif
#ifdef WCON_WINE_VIRTUAL
    struct wcon_pe_export ntalloc,ntfree;
    CHECK(wcon_pe_find_export(&pe,image,pe.image_size,"NtAllocateVirtualMemory",&ntalloc)==WCON_PE_OK);
    CHECK(wcon_pe_find_export(&pe,image,pe.image_size,"NtFreeVirtualMemory",&ntfree)==WCON_PE_OK);
    CHECK(!ntalloc.forwarder && !ntfree.forwarder && permissions(&pe,ntalloc.rva)==5 && permissions(&pe,ntfree.rva)==5);
    const struct wine_aros_vm_ops ops={NULL,reserve_vm,commit_vm,decommit_vm,release_vm,NULL};
    CHECK(wine_aros_vm_init(&vm,&ops,UINT64_C(0x220000000),UINT64_C(0x230000000),WINE_AROS_VM_NATIVE_ARM64));
#endif
#ifdef WCON_WINE_HEAP
    struct wcon_pe_export heap_exports[3];
    const char *heap_names[]={"RtlCreateHeap","RtlAllocateHeap","RtlFreeHeap"};
    for(unsigned i=0;i<3;++i) {
        CHECK(wcon_pe_find_export(&pe,image,pe.image_size,heap_names[i],&heap_exports[i])==WCON_PE_OK);
        CHECK(!heap_exports[i].forwarder && permissions(&pe,heap_exports[i].rva)==5);
    }
#endif
#ifdef WCON_WINE_QUERY
    struct wcon_pe_export ntquery;
    CHECK(wcon_pe_find_export(&pe,image,pe.image_size,"NtQueryVirtualMemory",&ntquery)==WCON_PE_OK);
    CHECK(!ntquery.forwarder && permissions(&pe,ntquery.rva)==5);
#endif
    image_bytes=pe.image_size;
    domain=api->create_domain(WineBootstrap,WineBootstrapEnd-WineBootstrap,0);CHECK(domain);
    CHECK(api->reserve_memory(domain,IMAGE_BASE,pe.image_size));
    for(uint32_t page=0;page<pe.image_size;page+=4096) CHECK(api->commit_memory(domain,IMAGE_BASE+page,3));
    bug("[WCONBOOT] prepared bytes=%u entry=%lx\n",pe.image_size,(unsigned long)(IMAGE_BASE+entry.rva));
#ifdef WCON_WINE_DISPATCHER
    /* Four zeroed TEB pages plus one per-thread admitted mailbox. Only the
     * Wine private syscall-frame field is initialized by this diagnostic. */
    CHECK(api->reserve_memory(domain,UINT64_C(0x201000000),5*4096));
    for(unsigned page=0;page<5;++page) CHECK(api->commit_memory(domain,UINT64_C(0x201000000)+page*4096,3));
#endif
#ifdef WCON_WINE_HEAP
    /* PEB plus Wine's debug-option terminator at PEB+8192; zero flags select
     * disabled debug output. This is not the complete process environment. */
    CHECK(api->reserve_memory(domain,UINT64_C(0x201010000),3*4096));
    for(unsigned page=0;page<3;++page) CHECK(api->commit_memory(domain,UINT64_C(0x201010000)+page*4096,3));
#endif
    pthread_t thread;CHECK(!pthread_create(&thread,NULL,client,NULL));
    size_t transferred=0;
    for(;;) {
        struct AROSRestrictedWork work;
        while(!api->take(&work)) { CHECK(!__atomic_load_n(&client_finished,__ATOMIC_ACQUIRE));KrnSwitch(); }
        uint64_t words[2];CHECK(work.length==256);memcpy(words,work.bytes,sizeof(words));
        if(words[0]==1) {
            CHECK(words[1]==transferred && transferred<pe.image_size);
            memcpy(work.bytes,image+transferred,256);transferred+=256;
            CHECK(api->complete(&work));
#ifdef WCON_WINE_DISPATCHER
        } else if(words[0]==3) {
            uint64_t protocol;memcpy(&protocol,work.bytes+16,8);
            CHECK(nt_requests<NT_REQUESTS);
#ifdef WCON_WINE_VIRTUAL
            if(nt_requests>=16 && nt_requests<20) {
                CHECK(protocol==2 && words[1]==((nt_requests&1)?0x1e:0x18));
                wine_aros_vm_dispatch(&vm,work.bytes);
                CHECK(le32(work.bytes)==0 && api->complete(&work));
                ++nt_requests;continue;
            }
#endif
#ifdef WCON_WINE_HEAP
            if(nt_requests>=20 && nt_requests<23) {
                CHECK(protocol==2 && words[1]==0x18);
                wine_aros_vm_dispatch(&vm,work.bytes);
                CHECK(le32(work.bytes)==0 && api->complete(&work));
                ++nt_requests;continue;
            }
#endif
#ifdef WCON_WINE_QUERY
            if(nt_requests>=23 && nt_requests<25) {
                CHECK(protocol==3 && words[1]==0x23);
                wine_aros_vm_dispatch(&vm,work.bytes);
                CHECK(le32(work.bytes)==0 && api->complete(&work));
                ++nt_requests;continue;
            }
#endif
            CHECK(protocol==1 && words[1]==(nt_requests<16?0x46:0xffff));
            uint64_t status=UINT64_C(0xc000001c); /* STATUS_INVALID_SYSTEM_SERVICE */
            if(words[1]==0x46) { KrnSwitch();status=0; }
            memset(work.bytes,0,256);memcpy(work.bytes,&status,8);
            CHECK(api->complete(&work));
            if(++nt_requests==NT_REQUESTS) break;
#endif
        } else {
            CHECK(words[0]==2 && transferred==pe.image_size);
            for(uint32_t page=0;page<pe.image_size;page+=4096)
                CHECK(api->protect_memory(domain,IMAGE_BASE+page,permissions(&pe,page)));
#ifdef WCON_WINE_QUERY
            unsigned char *page_protection=malloc(pe.image_size/4096);CHECK(page_protection);
            for(uint32_t page=0;page<pe.image_size;page+=4096) {
                unsigned access=permissions(&pe,page);
                page_protection[page/4096]=access==5?0x20:access==3?4:access==1?2:1;
            }
            CHECK(wine_aros_vm_register_image(&vm,IMAGE_BASE,pe.image_size,page_protection));
            free(page_protection);
#endif
            memset(work.bytes,0,256);uint64_t target=IMAGE_BASE+entry.rva;memcpy(work.bytes,&target,sizeof(target));
#ifdef WCON_WINE_DISPATCHER
            target=IMAGE_BASE+ntyield.rva;memcpy(work.bytes+8,&target,8);
            target=UINT64_C(0x201000000);memcpy(work.bytes+16,&target,8);
#ifdef WCON_WINE_VIRTUAL
            target=IMAGE_BASE+ntalloc.rva;memcpy(work.bytes+24,&target,8);
            target=IMAGE_BASE+ntfree.rva;memcpy(work.bytes+32,&target,8);
#ifdef WCON_WINE_QUERY
            target=IMAGE_BASE+ntquery.rva;memcpy(work.bytes+64,&target,8);
#endif
#ifdef WCON_WINE_HEAP
            for(unsigned i=0;i<3;++i) {
                target=IMAGE_BASE+heap_exports[i].rva;memcpy(work.bytes+40+i*8,&target,8);
            }
#endif
#endif
            CHECK(api->complete(&work));
#else
            CHECK(api->complete(&work));break;
#endif
        }
    }
    CHECK(!pthread_join(thread,NULL));
    /* A managed domain that remains open does not export a bulk snapshot.
     * Both DLL return values were checked in the isolated payload; EXIT
     * returns the first via result.value, with every copied request drained. */
    CHECK(result.status==0 && result.drained && result.value==16);
#ifdef WCON_WINE_DISPATCHER
    CHECK(nt_requests==NT_REQUESTS && result.replies==pe.image_size/256+1+NT_REQUESTS && !result.rejected);
#else
    CHECK(result.replies==pe.image_size/256+1 && !result.rejected);
#endif
#ifdef WCON_WINE_VIRTUAL
#ifdef WCON_WINE_HEAP
    /* Wine deliberately retains its process heap. Process teardown releases
     * those reservations only after the isolated thread has joined. */
    CHECK(vm.regions && !vm.poisoned && wine_aros_vm_destroy(&vm) && !vm.regions && !vm.images);
#else
    CHECK(!vm.regions && !vm.poisoned && wine_aros_vm_destroy(&vm));
#endif
#endif
    CHECK(api->close_domain(domain)==1);free(image);
    struct AROSRestrictedLifetime life;api->lifetime(&life);
    CHECK(!life.live && !life.pending && !life.pages && !life.domains && !life.shared_objects && !life.waits && !life.timed_waits);
#ifdef WCON_WINE_QUERY
    bug("[WCONBOOT] PASS wine_ntdll_pe=1 nt_yields=16 nt_memory=7 nt_query=2 image_base=1 heap_query=1 heap_create=1 heap_zero=512 heap_free=1 process_cleanup=1 invalid_service=1 retained_pages=0\n");
#elif defined(WCON_WINE_HEAP)
    bug("[WCONBOOT] PASS wine_ntdll_pe=1 nt_yields=16 nt_memory=7 heap_create=1 heap_zero=512 heap_free=1 process_cleanup=1 invalid_service=1 retained_pages=0\n");
#elif defined(WCON_WINE_VIRTUAL)
    bug("[WCONBOOT] PASS wine_ntdll_pe=1 nt_yields=16 nt_memory=4 zero_recommit=1 stack_parameters=1 invalid_service=1 retained_pages=0\n");
#elif defined(WCON_WINE_DISPATCHER)
    bug("[WCONBOOT] PASS wine_ntdll_pe=1 nt_yields=16 invalid_service=1 abi=1 retained_pages=0\n");
#else
    bug("[WCONBOOT] PASS wine_ntdll_pe=1 relocated=1 compared=16 mismatch=7 retained_pages=0\n");
#endif
    return 0;
}
