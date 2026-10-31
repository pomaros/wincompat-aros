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
#include "virtual.h"
#include "process.h"
APTR KernelBase;
extern const unsigned char WineBootstrap[],WineBootstrapEnd[],RawNtdll[],RawNtdllEnd[];
extern const unsigned char RawConsole[],RawConsoleEnd[],__wine_aros_dispatcher[];
static const struct AROSRestrictedAPI *api;
static uint64_t domain;
static struct AROSRestrictedResult result;
static struct wine_aros_vm vm;
static int finished;
#define CHECK(x) do { if(!(x)) { bug("[WCONPROCESS] FAIL line=%d\n",__LINE__);abort(); } } while(0)
#define NTDLL UINT64_C(0x200000000)
#define EXE UINT64_C(0x204000000)
#define TEB UINT64_C(0x201000000)
#define PEB UINT64_C(0x201010000)
#define STACK_BYTES (256*1024)
struct region { uint64_t base,size; unsigned char *bytes; };
static uint32_t le32(const unsigned char *p) { return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }
static int reserve_vm(void *p,uint64_t a,uint64_t n) { (void)p;return api->reserve_memory(domain,a,n); }
static int commit_vm(void *p,uint64_t a,unsigned n) { (void)p;return api->commit_memory(domain,a,n); }
static int decommit_vm(void *p,uint64_t a) { (void)p;return api->decommit_memory(domain,a); }
static int release_vm(void *p,uint64_t a) { (void)p;return api->release_memory(domain,a); }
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

static void reserve(uint64_t base,uint64_t size)
{
    CHECK(api->reserve_memory(domain,base,size));
    for(uint64_t offset=0;offset<size;offset+=4096) CHECK(api->commit_memory(domain,base+offset,3));
}
static uint64_t symbol(struct wcon_pe *pe,unsigned char *bytes,const char *name,unsigned access)
{
    struct wcon_pe_export entry;
    CHECK(wcon_pe_find_export(pe,bytes,pe->image_size,name,&entry)==WCON_PE_OK);
    CHECK(!entry.forwarder && permissions(pe,entry.rva)==access);
    return NTDLL+entry.rva;
}
static void publish(struct wcon_pe *pe,struct region *r)
{
    unsigned char *protection=malloc(r->size/4096);CHECK(protection);
    for(uint32_t page=0;page<r->size;page+=4096) {
        unsigned access=permissions(pe,page);
        CHECK(api->protect_memory(domain,r->base+page,access));
        protection[page/4096]=access==5?0x20:access==3?4:access==1?2:1;
    }
    CHECK(wine_aros_vm_register_image(&vm,r->base,r->size,protection));free(protection);
}
static void *client(void *unused)
{
    (void)unused;CHECK(api->run_domain_stacks(domain,3,STACK_BYTES,4096,&result));
    __atomic_store_n(&finished,1,__ATOMIC_RELEASE);return NULL;
}
int main(void)
{
    KernelBase=OpenResource((CONST_STRPTR)"kernel.resource");CHECK(KernelBase);
    intptr_t pointer=KrnGetSystemAttr(AROS_RESTRICTED_KATTR_API);CHECK(pointer && pointer!=-1);
    api=(const void *)pointer;CHECK(api->version==29 && api->size==sizeof(*api));
    struct wcon_pe pe[2];
    CHECK(wcon_pe_open(RawNtdll,RawNtdllEnd-RawNtdll,&pe[0])==WCON_PE_OK);
    CHECK(wcon_pe_open(RawConsole,RawConsoleEnd-RawConsole,&pe[1])==WCON_PE_OK);
    struct region regions[3]={{NTDLL,pe[0].image_size,NULL},{EXE,pe[1].image_size,NULL},{0,0,NULL}};
    for(unsigned i=0;i<2;++i) {
        regions[i].bytes=malloc(regions[i].size);CHECK(regions[i].bytes);
        CHECK(wcon_pe_materialize(&pe[i],regions[i].bytes,regions[i].size,regions[i].base)==WCON_PE_OK);
    }
    CHECK(permissions(&pe[1],pe[1].entry)==5);
    uint64_t dispatcher=symbol(&pe[0],regions[0].bytes,"__wine_syscall_dispatcher",3);
    uint64_t dispatcher_va=UINT64_C(0x400000000)+(__wine_aros_dispatcher-WineBootstrap);
    CHECK(dispatcher-NTDLL<=pe[0].image_size-8);
    memcpy(regions[0].bytes+dispatcher-NTDLL,&dispatcher_va,8);
    uint64_t ldr=symbol(&pe[0],regions[0].bytes,"LdrInitializeThunk",5);
    uint64_t start=symbol(&pe[0],regions[0].bytes,"RtlUserThreadStart",5);
    domain=api->create_domain(WineBootstrap,WineBootstrapEnd-WineBootstrap,0);CHECK(domain);
    const struct wine_aros_vm_ops ops={NULL,reserve_vm,commit_vm,decommit_vm,release_vm};
    CHECK(wine_aros_vm_init(&vm,&ops,UINT64_C(0x220000000),UINT64_C(0x230000000)));
    for(unsigned i=0;i<2;++i) reserve(regions[i].base,regions[i].size);
    reserve(TEB,5*4096);reserve(PEB,3*4096);
    static const uint16_t image[]={'C',':','\\','c','o','n','s','o','l','e','.','e','x','e'};
    static const uint16_t directory[]={'C',':','\\'};
    static const uint16_t dlls[]={'C',':','\\','w','i','n','d','o','w','s','\\','s','y','s','t','e','m','3','2'};
    static const uint16_t env[]={0,0};
    struct wine_aros_process_params params={0};
    params.environment=env;params.environment_units=2;
    params.strings[WINE_AROS_IMAGE_PATH]=(struct wine_aros_string){image,sizeof(image)/2};
    params.strings[WINE_AROS_COMMAND_LINE]=params.strings[WINE_AROS_IMAGE_PATH];
    params.strings[WINE_AROS_CURRENT_DIRECTORY]=(struct wine_aros_string){directory,sizeof(directory)/2};
    params.strings[WINE_AROS_DLL_PATH]=(struct wine_aros_string){dlls,sizeof(dlls)/2};
    size_t param_bytes=wine_aros_params_size(&params);CHECK(param_bytes);
    regions[2].size=param_bytes;
    CHECK(!wine_aros_vm_allocate(&vm,&regions[2].base,&regions[2].size,0x3000,4));
    regions[2].bytes=calloc(1,regions[2].size);CHECK(regions[2].bytes);
    CHECK(wine_aros_params_build(regions[2].bytes,regions[2].size,regions[2].base,&params)==param_bytes);
    bug("[WCONPROCESS] prepared ntdll=%lx exe=%lx entry=%lx params=%lx ldr=%lx\n",(unsigned long)NTDLL,(unsigned long)EXE,(unsigned long)(EXE+pe[1].entry),(unsigned long)regions[2].base,(unsigned long)ldr);
    pthread_t thread;CHECK(!pthread_create(&thread,NULL,client,NULL));
    unsigned index=0,nt_count=0;uint64_t offset=0;int described=0,published=0;
    while(!__atomic_load_n(&finished,__ATOMIC_ACQUIRE)) {
        struct AROSRestrictedWork work;
        if(!api->take(&work)) { KrnSwitch();continue; }
        uint64_t words[32];CHECK(work.length==256);memcpy(words,work.bytes,256);
        if(words[0]==10) {
            CHECK(index<3 && !described && words[1]==index && !published);
            memset(work.bytes,0,256);memcpy(work.bytes,&regions[index].base,8);memcpy(work.bytes+8,&regions[index].size,8);
            described=1;CHECK(api->complete(&work));
        } else if(words[0]==11) {
            CHECK(index<3 && described && words[1]==index && words[2]==offset && offset<regions[index].size && !published);
            memcpy(work.bytes,regions[index].bytes+offset,256);offset+=256;
            if(offset==regions[index].size) { ++index;offset=0;described=0; }
            CHECK(api->complete(&work));
        } else if(words[0]==12) {
            CHECK(index==3 && !published && words[1]>=STACK_BYTES && !(words[1]&15));publish(&pe[0],&regions[0]);publish(&pe[1],&regions[1]);published=1;
            uint64_t reply[32]={ldr,TEB,PEB,words[1],EXE+pe[1].entry,start,regions[2].base,EXE,words[1]-STACK_BYTES};
            memcpy(work.bytes,reply,256);CHECK(api->complete(&work));
            bug("[WCONPROCESS] entering real LdrInitializeThunk\n");
        } else {
            CHECK(published && words[0]==3 && ++nt_count<1024);
            bug("[WCONPROCESS] NT id=%lx protocol=%lu args=%lx,%lx,%lx,%lx,%lx,%lx\n",(unsigned long)words[1],(unsigned long)words[2],(unsigned long)words[4],(unsigned long)words[5],(unsigned long)words[6],(unsigned long)words[7],(unsigned long)words[8],(unsigned long)words[9]);
            if((words[2]==2 && (words[1]==0x18 || words[1]==0x1e)) || (words[2]==3 && words[1]==0x23)) {
                wine_aros_vm_dispatch(&vm,work.bytes);CHECK(api->complete(&work));
            } else {
                /* Exploration stop: leave the actual call pending for debugger
                 * inspection. Supervisor bounds the run; no synthetic NT success. */
                bug("[WCONPROCESS] unsupported NT service held for debugger id=%lx\n",(unsigned long)words[1]);
                for(;;) KrnSwitch();
            }
        }
    }
    CHECK(!pthread_join(thread,NULL));
    bug("[WCONPROCESS] returned status=%ld value=%lx calls=%u; startup not qualified\n",(long)result.status,(unsigned long)result.value,nt_count);
    bug("[WCONPROCESS] exit pc=%lx esr=%lx far=%lx\n",(unsigned long)result.pc,(unsigned long)result.esr,(unsigned long)result.far);
    CHECK(wine_aros_vm_destroy(&vm));CHECK(api->close_domain(domain)==1);
    for(unsigned i=0;i<3;++i) free(regions[i].bytes);
    return 20;
}
