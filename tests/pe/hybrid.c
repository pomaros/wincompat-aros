/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "image.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void put(unsigned char *p,uint64_t n,unsigned width)
{ for(unsigned i=0;i<width;++i)p[i]=(unsigned char)(n>>(8*i)); }
static uint32_t get32(const unsigned char *p)
{ return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }
static void synthetic(void)
{
    unsigned char file[1536]={0},image[12288];struct wcon_pe pe,unchanged;
    put(file,0x5a4d,2);put(file+60,64,4);put(file+64,0x4550,4);
    put(file+68,WCON_PE_ARM64,2);put(file+70,2,2);put(file+84,240,2);
    unsigned char *opt=file+88,*sections=opt+240;
    put(opt,0x20b,2);put(opt+16,4096,4);put(opt+24,0x180000000ULL,8);
    put(opt+32,4096,4);put(opt+36,512,4);put(opt+56,sizeof(image),4);put(opt+60,512,4);put(opt+108,16,4);
    put(opt+192,8192,4);put(opt+196,320,4);
    for(unsigned i=0;i<2;++i) {
        unsigned char *s=sections+40*i;
        put(s+8,512,4);put(s+12,4096*(i+1),4);put(s+16,512,4);put(s+20,512*(i+1),4);
        put(s+36,i?0x40000000:0x60000000,4);
    }
    unsigned char *cfg=file+1024,*table=cfg+352,*block=table+20;
    put(cfg,320,4);put(cfg+200,0x180002140ULL,8);put(cfg+320,1,4);put(cfg+224,352,4);put(cfg+228,2,2);
    put(table,1,4);put(table+4,36,4);put(table+8,6,8);put(table+16,24,4);
    put(block,4096,4);put(block+4,24,4);
    put(block+8,0xc010,2); /* zero eight bytes */
    put(block+10,0x9020,2);put(block+12,0x12345678,4);
    put(block+16,0x6030,2);put(block+18,3,2); /* delta -3*4 */
    put(block+20,0xa040,2);put(block+22,2,2); /* delta +2*8 */
    memset(file+512+16,0xff,8);put(file+512+48,10,4);put(file+512+64,1,4);
    memset(&pe,0x5a,sizeof(pe));unchanged=pe;
    assert(wcon_pe_open(file,sizeof(file),&pe)==WCON_PE_ARCH && !memcmp(&pe,&unchanged,sizeof(pe)));
    assert(wcon_pe_open_machine(file,sizeof(file),WCON_PE_AMD64,&pe)==WCON_PE_ARCH);
    assert(wcon_pe_open_machine(file,sizeof(file),0,&pe)==WCON_PE_ARCH);
    assert(wcon_pe_open_machine(file,sizeof(file),WCON_PE_ARM64X,&pe)==WCON_PE_OK);
    assert(pe.machine==WCON_PE_ARM64X);
    assert(wcon_pe_materialize(&pe,image,sizeof(image),pe.preferred_base)==WCON_PE_ARCH);
    assert(wcon_pe_copy_arm64ec_image(&pe,image,sizeof(image))==WCON_PE_OK);
    assert(!get32(image+4112) && !get32(image+4116));
    assert(get32(image+4128)==0x12345678 && get32(image+4144)==0xfffffffe && get32(image+4160)==17);
    assert(get32(file+512+48)==10); /* source remains immutable */
    assert(wcon_pe_copy_arm64ec_image(&pe,image,sizeof(image)-1)==WCON_PE_RANGE);
    put(table,2,4);assert(wcon_pe_copy_arm64ec_image(&pe,image,sizeof(image))==WCON_PE_FORMAT);put(table,1,4);
    put(table+8,5,8);assert(wcon_pe_copy_arm64ec_image(&pe,image,sizeof(image))==WCON_PE_FORMAT);put(table+8,6,8);
    put(cfg+228,3,2);assert(wcon_pe_copy_arm64ec_image(&pe,image,sizeof(image))==WCON_PE_RANGE);put(cfg+228,2,2);
    put(table+4,512,4);assert(wcon_pe_copy_arm64ec_image(&pe,image,sizeof(image))==WCON_PE_RANGE);put(table+4,36,4);
    put(block+4,25,4);assert(wcon_pe_copy_arm64ec_image(&pe,image,sizeof(image))==WCON_PE_FORMAT);put(block+4,24,4);
    put(block,12288,4);assert(wcon_pe_copy_arm64ec_image(&pe,image,sizeof(image))==WCON_PE_RANGE);put(block,4096,4);
    put(block+20,0xf040,2);assert(wcon_pe_copy_arm64ec_image(&pe,image,sizeof(image))==WCON_PE_FORMAT);put(block+20,0xa040,2);
    put(block+20,0xd040,2);assert(wcon_pe_copy_arm64ec_image(&pe,image,sizeof(image))==WCON_PE_FORMAT);put(block+20,0xa040,2);
    put(block+8,0,2);assert(wcon_pe_copy_arm64ec_image(&pe,image,sizeof(image))==WCON_PE_FORMAT);put(block+8,0xc010,2);
    pe.machine=WCON_PE_ARM64;assert(wcon_pe_copy_arm64ec_image(&pe,image,sizeof(image))==WCON_PE_ARCH);
    puts("PASS synthetic hybrid fixups: zero/value/signed-delta, immutable source, bounds/refusals");
}
int main(int argc,char **argv)
{
    assert(argc==8);synthetic();
    for(unsigned i=0;i<4;++i) {
        FILE *f=fopen(argv[1+i],"rb");assert(f);assert(!fseek(f,0,SEEK_END));long size=ftell(f);assert(size>0);rewind(f);
        unsigned char *file=malloc((size_t)size);assert(file);assert(fread(file,1,(size_t)size,f)==(size_t)size);fclose(f);
        uint16_t machines[]={WCON_PE_ARM64X,WCON_PE_AMD64,WCON_PE_ARM64EC,WCON_PE_ARM64};
        struct wcon_pe pe,sentinel;memset(&pe,0x55,sizeof(pe));sentinel=pe;
        if(i<3)assert(wcon_pe_open(file,(size_t)size,&pe)==WCON_PE_ARCH && !memcmp(&pe,&sentinel,sizeof(pe)));
        assert(wcon_pe_open_machine(file,(size_t)size,machines[i],&pe)==WCON_PE_OK && pe.machine==machines[i]);
        unsigned char *image=malloc(pe.image_size);assert(image);
        assert(wcon_pe_copy_image(&pe,image,pe.image_size)==WCON_PE_OK);
        if(i==0) {
            struct wcon_pe_export symbol;
            assert(wcon_pe_find_export(&pe,image,pe.image_size,"LdrInitializeThunk",&symbol)==WCON_PE_OK);
            assert(symbol.rva==strtoul(argv[5],NULL,16));
            assert(wcon_pe_copy_arm64ec_image(&pe,image,pe.image_size)==WCON_PE_OK);
            uint32_t nt=get32(image+60),optional=nt+24;
            assert((get32(image+nt+4)&65535)==strtoul(argv[7],NULL,16));
            for(unsigned d=0;d<16;++d) {pe.directories[d][0]=get32(image+optional+112+d*8);pe.directories[d][1]=get32(image+optional+116+d*8);}
            assert(wcon_pe_find_export(&pe,image,pe.image_size,"LdrInitializeThunk",&symbol)==WCON_PE_OK);
            assert(symbol.rva==strtoul(argv[6],NULL,16) && strcmp(argv[5],argv[6]));
            printf("PASS real ARM64X projection: native/export=%s hybrid/export=%s projected-machine=%s (not executed)\n",argv[5],argv[6],argv[7]);
        } else {
            int result=wcon_pe_materialize(&pe,image,pe.image_size,0x200000000ULL);
            assert(result==(pe.directories[5][1]?WCON_PE_OK:WCON_PE_RELOCATION));
        }
        printf("PASS real machine admission %x (not executed)\n",pe.machine);
        free(image);free(file);
    }
    return 0;
}
