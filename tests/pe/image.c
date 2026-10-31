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
int main(int argc,char **argv)
{
    fixture();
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
    return 0;
}
