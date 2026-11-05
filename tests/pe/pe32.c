/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "image.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void put(unsigned char *p,uint64_t v,unsigned n) { for(unsigned i=0;i<n;++i)p[i]=(unsigned char)(v>>(8*i)); }
static uint32_t get(const unsigned char *p) { return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }
static void layout(void)
{
    unsigned char file[1536]={0},image[12288];struct wcon_pe pe,sentinel;
    put(file,0x5a4d,2);put(file+60,64,4);put(file+64,0x4550,4);
    put(file+68,WCON_PE_I386,2);put(file+70,2,2);put(file+84,224,2);
    unsigned char *o=file+88,*s=o+224;
    put(o,0x10b,2);put(o+16,4096,4);put(o+28,0x400000,4);
    put(o+32,4096,4);put(o+36,512,4);put(o+56,sizeof(image),4);put(o+60,512,4);put(o+92,16,4);
    put(o+136,8192,4);put(o+140,12,4);
    put(s+8,512,4);put(s+12,4096,4);put(s+16,512,4);put(s+20,512,4);put(s+36,0x60000000,4);
    s+=40;put(s+8,512,4);put(s+12,8192,4);put(s+16,512,4);put(s+20,1024,4);put(s+36,0x40000000,4);
    put(file+520,0x401234,4);memset(file+524,0x7b,4);
    put(file+1024,4096,4);put(file+1028,12,4);put(file+1032,0x3008,2);
    assert(wcon_pe_open_machine(file,sizeof(file),WCON_PE_I386,&pe)==WCON_PE_OK);
    assert(pe.preferred_base==0x400000 && pe.directories[5][0]==8192);
    assert(wcon_pe_materialize(&pe,image,sizeof(image),0x200000)==WCON_PE_OK);
    assert(get(image+4104)==0x201234 && get(image+4108)==0x7b7b7b7b);
    assert(wcon_pe_materialize(&pe,image,sizeof(image),0x600000)==WCON_PE_OK);
    assert(get(image+4104)==0x601234 && get(image+4108)==0x7b7b7b7b);
    assert(wcon_pe_materialize(&pe,image,sizeof(image),UINT64_C(0x100000000))==WCON_PE_RANGE);
    assert(wcon_pe_materialize(&pe,image,sizeof(image),UINT64_C(0xffff0000))==WCON_PE_OK);
    put(file+1032,0xa008,2);
    assert(wcon_pe_materialize(&pe,image,sizeof(image),0x600000)==WCON_PE_RELOCATION);
    put(file+1032,0x3008,2);
    memset(&sentinel,0xa5,sizeof(sentinel));pe=sentinel;
    assert(wcon_pe_open(file,sizeof(file),&pe)==WCON_PE_ARCH && !memcmp(&pe,&sentinel,sizeof(pe)));
    put(o,0x20b,2);assert(wcon_pe_open_machine(file,sizeof(file),WCON_PE_I386,&pe)==WCON_PE_FORMAT);put(o,0x10b,2);
    put(o+28,0xffff0000,4);put(o+56,0x20000,4);
    assert(wcon_pe_open_machine(file,sizeof(file),WCON_PE_I386,&pe)==WCON_PE_RANGE);
    put(o+28,0x400000,4);put(o+56,sizeof(image),4);
    for(size_t n=0;n<sizeof(file);++n)assert(wcon_pe_open_machine(file,n,WCON_PE_I386,&pe)!=WCON_PE_OK);
    puts("PASS PE32 headers, HIGHLOW positive/negative deltas, adjacent-byte preservation, truncation and 4GiB bounds");
}
static void imports(void)
{
    unsigned char image[2][4096]={{0}};struct wcon_pe pe[2]={{0}};
    struct wcon_pe_module modules[2];
    for(unsigned i=0;i<2;++i) {
        pe[i].machine=WCON_PE_I386;pe[i].image_size=4096;
        modules[i]=(struct wcon_pe_module){i?"api.dll":"app.exe",&pe[i],image[i],4096,0x400000+i*0x10000};
    }
    pe[0].directories[1][0]=256;pe[0].directories[1][1]=40;
    pe[0].directories[12][0]=512;pe[0].directories[12][1]=12;
    put(image[0]+256,400,4);put(image[0]+268,450,4);put(image[0]+272,512,4);
    strcpy((char *)image[0]+450,"API.DLL");
    put(image[0]+400,0x80000007,4);put(image[0]+404,600,4);strcpy((char *)image[0]+602,"Function");
    pe[1].directories[0][0]=256;pe[1].directories[0][1]=128;
    put(image[1]+272,7,4);put(image[1]+276,1,4);put(image[1]+280,1,4);
    put(image[1]+284,320,4);put(image[1]+288,324,4);put(image[1]+292,328,4);
    put(image[1]+320,768,4);put(image[1]+324,340,4);strcpy((char *)image[1]+340,"Function");
    memset(image[0]+512,0x5a,16);struct wcon_pe_fixup fixups[4];size_t used=99;
    assert(wcon_pe_bind_imports(modules,2,fixups,4,&used)==WCON_PE_OK && used==2);
    assert(get(image[0]+512)==0x410300 && get(image[0]+516)==0x410300);
    assert(get(image[0]+520)==0x5a5a5a5a && get(image[0]+524)==0x5a5a5a5a);
    unsigned char before[4096];memcpy(before,image[0],4096);
    modules[1].base=UINT64_C(0x100000000);used=99;
    assert(wcon_pe_bind_imports(modules,2,fixups,4,&used)==WCON_PE_RANGE && used==99 && !memcmp(before,image[0],4096));
    modules[1].base=0x410000;
    put(image[0]+404,0x80010007,4);memcpy(before,image[0],4096);
    assert(wcon_pe_bind_imports(modules,2,fixups,4,&used)==WCON_PE_FORMAT && used==99 && !memcmp(before,image[0],4096));
    put(image[0]+404,600,4);memcpy(before,image[0],4096);
    assert(wcon_pe_bind_imports(modules,2,fixups,1,&used)==WCON_PE_CAPACITY && !memcmp(before,image[0],4096));
    puts("PASS PE32 named/ordinal imports, four-byte IAT stores and transactional malformed/capacity/address refusals");
}
int main(int argc,char **argv)
{
    layout();imports();
    for(int i=1;i<argc;++i) {
        FILE *f=fopen(argv[i],"rb");assert(f && !fseek(f,0,SEEK_END));long n=ftell(f);assert(n>0 && !fseek(f,0,SEEK_SET));
        unsigned char *raw=malloc((size_t)n);assert(raw && fread(raw,1,(size_t)n,f)==(size_t)n);fclose(f);
        struct wcon_pe pe;int rc=wcon_pe_open_machine(raw,(size_t)n,WCON_PE_I386,&pe);
        if(rc)fprintf(stderr,"PE32 admission error=%d file=%s\n",rc,argv[i]);assert(!rc);
        unsigned char *mapped=malloc(pe.image_size);assert(mapped);
        assert(wcon_pe_materialize(&pe,mapped,pe.image_size,pe.preferred_base)==WCON_PE_OK);
        assert(wcon_pe_materialize(&pe,mapped,pe.image_size,0x10000000)==WCON_PE_OK);
        printf("PASS real PE32 materialized bytes=%u preferred=%llx entry=%x imports=%u file=%s\n",pe.image_size,(unsigned long long)pe.preferred_base,pe.entry,pe.directories[1][1],argv[i]);
        free(mapped);free(raw);
    }
    return 0;
}
