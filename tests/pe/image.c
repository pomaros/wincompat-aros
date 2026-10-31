/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "image.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void put(unsigned char *p,uint64_t n,unsigned bytes) { for(unsigned i=0;i<bytes;++i)p[i]=(unsigned char)(n>>(8*i)); }
static uint64_t get(const unsigned char *p) { uint64_t n=0;for(unsigned i=0;i<8;++i)n|=(uint64_t)p[i]<<(8*i);return n; }
static void fixture(void)
{
    unsigned char file[1536]={0},image[12288];struct wcon_pe p,sentinel;
    put(file,0x5a4d,2);put(file+60,64,4);put(file+64,0x4550,4);
    put(file+68,0xaa64,2);put(file+70,2,2);put(file+84,240,2);put(file+86,2,2);
    unsigned char *o=file+88;put(o,0x20b,2);put(o+16,4096,4);put(o+24,0x140000000ULL,8);
    put(o+32,4096,4);put(o+36,512,4);put(o+56,12288,4);put(o+60,512,4);put(o+108,16,4);
    put(o+152,8192,4);put(o+156,12,4);
    unsigned char *s=o+240;put(s+8,512,4);put(s+12,4096,4);put(s+16,512,4);put(s+20,512,4);put(s+36,0x60000000,4);
    s+=40;put(s+8,512,4);put(s+12,8192,4);put(s+16,512,4);put(s+20,1024,4);put(s+36,0x40000000,4);
    put(file+520,0x140001234ULL,8);put(file+1024,4096,4);put(file+1028,12,4);put(file+1032,0xa008,2);
    assert(wcon_pe_open(file,sizeof(file),&p)==WCON_PE_OK);
    assert(wcon_pe_copy_image(&p,image,sizeof(image))==WCON_PE_OK);
    assert(get(image+4104)==0x140001234ULL); /* Wine must apply this delta exactly once. */
    assert(wcon_pe_copy_image(&p,image,sizeof(image)-1)==WCON_PE_RANGE);
    assert(wcon_pe_materialize(&p,image,sizeof(image),0x200000000ULL)==WCON_PE_OK);
    assert(get(image+4104)==0x200001234ULL);
    for(unsigned i=4608;i<8192;++i)assert(image[i]==0);
    assert(wcon_pe_materialize(&p,image,sizeof(image)-1,0x200000000ULL)==WCON_PE_RANGE);
    assert(wcon_pe_materialize(&p,image,sizeof(image),0x200000001ULL)==WCON_PE_RANGE);
    memset(&sentinel,0xa5,sizeof(sentinel));p=sentinel;
    put(file+68,0x8664,2);assert(wcon_pe_open(file,sizeof(file),&p)==WCON_PE_ARCH);assert(!memcmp(&p,&sentinel,sizeof(p)));put(file+68,0xaa64,2);
    assert(wcon_pe_open(file,63,&p)==WCON_PE_FORMAT);
    put(s+12,4096,4);assert(wcon_pe_open(file,sizeof(file),&p)==WCON_PE_OVERLAP);put(s+12,8192,4);
    put(s-40+36,0xe0000000,4);assert(wcon_pe_open(file,sizeof(file),&p)==WCON_PE_FORMAT);put(s-40+36,0x60000000,4);
    put(o+152,12288,4);assert(wcon_pe_open(file,sizeof(file),&p)==WCON_PE_RANGE);put(o+152,8192,4);
    assert(wcon_pe_open(file,sizeof(file),&p)==WCON_PE_OK);
    put(file+1032,0x3008,2);assert(wcon_pe_materialize(&p,image,sizeof(image),0x200000000ULL)==WCON_PE_RELOCATION);put(file+1032,0xa008,2);
    put(file+1028,10,4);assert(wcon_pe_materialize(&p,image,sizeof(image),0x200000000ULL)==WCON_PE_RELOCATION);put(file+1028,12,4);
    put(file+1024,12288,4);assert(wcon_pe_materialize(&p,image,sizeof(image),0x200000000ULL)==WCON_PE_RELOCATION);
    puts("PASS synthetic ARM64 PE: exact DIR64 relocation, zero fill and malformed/refusal cases");
}
static void forwarders(void)
{
    unsigned char data[3][4096]={{0}};struct wcon_pe pe[3]={{0}};
    struct wcon_pe_module modules[3];const char *names[]={"app.exe","a.dll","b.dll"};
    for(unsigned i=0;i<3;++i) {
        pe[i].image_size=4096;
        modules[i]=(struct wcon_pe_module){names[i],&pe[i],data[i],4096,UINT64_C(0x200000000)+i*65536};
        if(!i) continue;
        pe[i].directories[0][0]=256;pe[i].directories[0][1]=256;
        put(data[i]+256+16,7,4);put(data[i]+256+20,1,4);put(data[i]+256+24,1,4);
        put(data[i]+256+28,320,4);put(data[i]+256+32,324,4);put(data[i]+256+36,328,4);
        put(data[i]+320,768,4);put(data[i]+324,336,4);strcpy((char *)data[i]+336,"Symbol");
    }
    pe[0].directories[1][0]=1024;pe[0].directories[1][1]=40;
    pe[0].directories[12][0]=1200;pe[0].directories[12][1]=16;
    put(data[0]+1024,1100,4);put(data[0]+1036,1150,4);put(data[0]+1040,1200,4);
    strcpy((char *)data[0]+1150,"A.DLL");put(data[0]+1100,UINT64_C(0x8000000000000007),8);
    struct wcon_pe_fixup scratch[4];size_t used=0;
    assert(wcon_pe_bind_imports(modules,3,scratch,4,&used)==WCON_PE_OK && used==1);
    assert(get(data[0]+1200)==modules[1].base+768);
    put(data[1]+320,368,4);strcpy((char *)data[1]+368,"b.Symbol");
    assert(wcon_pe_bind_imports(modules,3,scratch,4,&used)==WCON_PE_OK);
    assert(get(data[0]+1200)==modules[2].base+768);
    put(data[2]+320,368,4);strcpy((char *)data[2]+368,"a.#7");
    used=55;
    assert(wcon_pe_bind_imports(modules,3,scratch,4,&used)==WCON_PE_FORMAT);
    assert(used==55 && get(data[0]+1200)==modules[2].base+768);
    /* Invalid named-export ordinal must not index beyond the function table. */
    put(data[2]+328,1,2);struct wcon_pe_export symbol={111,NULL};
    assert(wcon_pe_find_export(&pe[2],data[2],4096,"Symbol",&symbol)==WCON_PE_FORMAT);
    assert(symbol.rva==111 && !symbol.forwarder);
    puts("PASS ordinal import, named forwarder, cyclic ordinal forwarder refusal, malformed export ordinal");
}
static void graph(char **paths)
{
    struct wcon_pe pe[4];struct wcon_pe_module modules[4];
    unsigned char *files[4],*images[4],*original[4];
    struct wcon_pe_fixup *scratch=calloc(16384,sizeof(*scratch));assert(scratch);
    for(unsigned i=0;i<4;++i) {
        FILE *f=fopen(paths[i],"rb");assert(f);assert(!fseek(f,0,SEEK_END));long length=ftell(f);assert(length>0);rewind(f);
        files[i]=malloc((size_t)length);assert(files[i]);assert(fread(files[i],1,(size_t)length,f)==(size_t)length);fclose(f);
        assert(wcon_pe_open(files[i],(size_t)length,&pe[i])==WCON_PE_OK);
        images[i]=malloc(pe[i].image_size);original[i]=malloc(pe[i].image_size);assert(images[i] && original[i]);
        const char *name=strrchr(paths[i],'/');name=name?name+1:paths[i];
        modules[i]=(struct wcon_pe_module){name,&pe[i],images[i],pe[i].image_size,UINT64_C(0x200000000)+i*UINT64_C(0x1000000)};
        assert(wcon_pe_materialize(&pe[i],images[i],pe[i].image_size,modules[i].base)==WCON_PE_OK);
        memcpy(original[i],images[i],pe[i].image_size);
    }
    size_t used=12345;
    assert(wcon_pe_bind_imports(modules,3,scratch,16384,&used)==WCON_PE_NOT_FOUND);
    assert(used==12345);
    for(unsigned i=0;i<4;++i)assert(!memcmp(original[i],images[i],pe[i].image_size));
    assert(wcon_pe_bind_imports(modules,4,scratch,1,&used)==WCON_PE_CAPACITY);
    assert(used==12345);
    for(unsigned i=0;i<4;++i)assert(!memcmp(original[i],images[i],pe[i].image_size));
    uint64_t saved_base=modules[3].base;modules[3].base=modules[2].base;
    assert(wcon_pe_bind_imports(modules,4,scratch,16384,&used)==WCON_PE_OVERLAP);modules[3].base=saved_base;
    assert(wcon_pe_bind_imports(modules,4,scratch,16384,&used)==WCON_PE_OK);
    unsigned application=0;
    for(size_t i=0;i<used;++i) {
        assert(get(images[scratch[i].module]+scratch[i].rva)==scratch[i].value);
        int owned=0;for(unsigned j=0;j<4;++j)if(scratch[i].value>=modules[j].base && scratch[i].value-modules[j].base<pe[j].image_size)owned=1;
        assert(owned);application+=scratch[i].module==0;
    }
    assert(application==13);
    printf("PASS bound real Wine graph modules=4 imports=%zu application=13 missing_dependency=refused small_plan=refused overlap=refused no_partial_write=1 (not executed)\n",used);
    for(unsigned i=0;i<4;++i){free(files[i]);free(images[i]);free(original[i]);}free(scratch);
}
int main(int argc,char **argv)
{
    fixture();forwarders();
    for(int i=1;i<argc;++i) {
        FILE *f=fopen(argv[i],"rb");assert(f);assert(!fseek(f,0,SEEK_END));long length=ftell(f);assert(length>0);rewind(f);
        unsigned char *file=malloc((size_t)length);assert(file);assert(fread(file,1,(size_t)length,f)==(size_t)length);fclose(f);
        struct wcon_pe p;int rc=wcon_pe_open(file,(size_t)length,&p);
        if(rc){fprintf(stderr,"PE validation failed %s error=%d\n",argv[i],rc);return 1;}
        unsigned char *image=malloc(p.image_size);assert(image);
        assert(wcon_pe_materialize(&p,image,p.image_size,p.preferred_base)==WCON_PE_OK);
        rc=wcon_pe_materialize(&p,image,p.image_size,0x200000000ULL);
        if(p.directories[5][1])assert(rc==WCON_PE_OK);else assert(rc==WCON_PE_RELOCATION);
        printf("PASS materialized %s sections=%u bytes=%u relocations=%s (not executed)\n",argv[i],p.sections,p.image_size,p.directories[5][1]?"DIR64":"absent/refused");
        if(strstr(argv[i],"/ntdll.dll")) {
            const char *names[]={"__wine_syscall_dispatcher","__wine_unix_call_dispatcher","LdrInitializeThunk","RtlUserThreadStart"};
            for(unsigned j=0;j<4;++j) {
                struct wcon_pe_export symbol;
                assert(wcon_pe_find_export(&p,image,p.image_size,names[j],&symbol)==WCON_PE_OK);
                assert(symbol.rva && !symbol.forwarder);
            }
        }
        if(strstr(argv[i],"/kernel32.dll")) {
            struct wcon_pe_export symbol;
            assert(wcon_pe_find_export(&p,image,p.image_size,"CreateFileW",&symbol)==WCON_PE_OK);
            assert(!symbol.forwarder); /* Wine emits an import thunk for CreateFileW. */
            assert(wcon_pe_find_export(&p,image,p.image_size,"CtrlRoutine",&symbol)==WCON_PE_OK);
            assert(symbol.forwarder && !strcmp(symbol.forwarder,"kernelbase.CtrlRoutine"));
        }
        struct wcon_pe_export absent={1234,NULL};
        assert(wcon_pe_find_export(&p,image,p.image_size,"__not_a_real_wcon_export__",&absent)==WCON_PE_NOT_FOUND);
        assert(absent.rva==1234 && !absent.forwarder);
        free(image);free(file);
    }
    if(argc==5) graph(argv+1);
    return 0;
}
