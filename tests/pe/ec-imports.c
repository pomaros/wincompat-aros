/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "image.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t get32(const unsigned char *p)
{ return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }
static uint64_t get64(const unsigned char *p)
{ return get32(p)|(uint64_t)get32(p+4)<<32; }
static void put32(unsigned char *p,uint32_t value)
{ for(unsigned i=0;i<4;++i)p[i]=(unsigned char)(value>>(i*8)); }
static unsigned char *load(const char *name,size_t *bytes)
{
    FILE *f=fopen(name,"rb");assert(f);assert(!fseek(f,0,SEEK_END));long n=ftell(f);assert(n>0);rewind(f);
    unsigned char *file=malloc((size_t)n);assert(file);assert(fread(file,1,(size_t)n,f)==(size_t)n);assert(!fclose(f));*bytes=(size_t)n;return file;
}
int main(int argc,char **argv)
{
    assert(argc==5);size_t sizes[2],needed=0;unsigned expected=(unsigned)strtoul(argv[3],NULL,10);assert(expected);
    unsigned char *files[2]={load(argv[1],&sizes[0]),load(argv[2],&sizes[1])};
    struct wcon_pe source,pe[2],sentinel;
    assert(wcon_pe_open_machine(files[0],sizes[0],WCON_PE_ARM64X,&source)==WCON_PE_OK);
    assert(wcon_pe_open_machine(files[1],sizes[1],WCON_PE_ARM64EC,&pe[1])==WCON_PE_OK);
    unsigned char *image[2]={malloc(source.image_size),malloc(pe[1].image_size)};assert(image[0] && image[1]);
    uint64_t bases[2]={UINT64_C(0x200000000),UINT64_C(0x210000000)};
    assert(wcon_pe_materialize_arm64ec(&source,image[0],source.image_size,bases[0],NULL,0,&needed)==WCON_PE_CAPACITY);
    void *scratch=malloc(needed);assert(scratch);
    assert(wcon_pe_materialize_arm64ec(&source,image[0],source.image_size,bases[0],scratch,needed,&needed)==WCON_PE_OK);free(scratch);
    memset(&pe[0],0x55,sizeof(pe[0]));memcpy(&sentinel,&pe[0],sizeof(sentinel));
    assert(wcon_pe_arm64ec_view(&source,image[0],source.image_size,UINT64_C(0x300000000),&pe[0])==WCON_PE_RANGE && !memcmp(&pe[0],&sentinel,sizeof(sentinel)));
    assert(wcon_pe_arm64ec_view(&source,image[0],source.image_size,bases[0],&pe[0])==WCON_PE_OK && pe[0].mapped_view);
    assert(wcon_pe_copy_image(&pe[0],image[0],source.image_size)==WCON_PE_ARCH);
    assert(wcon_pe_materialize(&pe[0],image[0],source.image_size,bases[0])==WCON_PE_ARCH);
    assert(wcon_pe_materialize(&pe[1],image[1],pe[1].image_size,bases[1])==WCON_PE_OK);
    unsigned char *before[2]={malloc(pe[0].image_size),malloc(pe[1].image_size)};assert(before[0] && before[1]);
    for(unsigned i=0;i<2;++i)memcpy(before[i],image[i],pe[i].image_size);
    struct wcon_pe_module modules[2]={{"ntdll.dll",&pe[0],image[0],pe[0].image_size,bases[0]},
        {"box64ec.dll",&pe[1],image[1],pe[1].image_size,bases[1]}};
    struct wcon_pe_fixup *fixups=calloc(expected,sizeof(*fixups));assert(fixups);size_t used=1234;
    assert(wcon_pe_bind_imports(modules+1,1,fixups,expected,&used)==WCON_PE_NOT_FOUND && used==1234);
    assert(wcon_pe_bind_imports(modules,2,fixups,expected-1,&used)==WCON_PE_CAPACITY && used==1234);
    for(unsigned i=0;i<2;++i)assert(!memcmp(before[i],image[i],pe[i].image_size));
    assert(wcon_pe_bind_imports(modules,2,fixups,expected,&used)==WCON_PE_OK && used==expected);
    for(size_t i=0;i<used;++i) {
        assert(fixups[i].module==1 && get64(image[1]+fixups[i].rva)==fixups[i].value);
        assert(fixups[i].value>=bases[0] && fixups[i].value-bases[0]<pe[0].image_size);
        printf("IAT %x %llx\n",fixups[i].rva,(unsigned long long)fixups[i].value);
    }
    struct wcon_pe_ec_metadata meta;
    assert(wcon_pe_arm64ec_metadata(&pe[1],image[1],pe[1].image_size,bases[1],&meta)==WCON_PE_OK);
    assert(meta.auxiliary_iat && meta.auxiliary_iat_copy);
    size_t auxiliary_bytes=((size_t)expected+1)*8;
    assert(meta.auxiliary_iat<=pe[1].image_size && auxiliary_bytes<=pe[1].image_size-meta.auxiliary_iat);
    assert(meta.auxiliary_iat_copy<=pe[1].image_size && auxiliary_bytes<=pe[1].image_size-meta.auxiliary_iat_copy);
    assert(!memcmp(image[1]+meta.auxiliary_iat,before[1]+meta.auxiliary_iat,auxiliary_bytes));
    assert(!memcmp(image[1]+meta.auxiliary_iat_copy,before[1]+meta.auxiliary_iat_copy,auxiliary_bytes));
    static const char *exports[]={"BTCpu64IsProcessorFeaturePresent","BeginSimulation","DispatchJump","ExitToX64","ProcessInit","ResetToConsistentState","RetToEntryThunk","ThreadInit","ThreadTerm","UpdateProcessorInformation"};
    for(unsigned i=0;i<sizeof(exports)/sizeof(*exports);++i) {
        struct wcon_pe_export symbol;uint32_t target;
        assert(wcon_pe_find_export(&pe[1],image[1],pe[1].image_size,exports[i],&symbol)==WCON_PE_OK && !symbol.forwarder);
        assert(wcon_pe_arm64ec_redirect(&pe[1],image[1],pe[1].image_size,bases[1],symbol.rva,&target)==WCON_PE_OK);
        printf("EXPORT %s %x %x\n",exports[i],symbol.rva,target);
    }
    uint32_t entry;
    assert(wcon_pe_arm64ec_redirect(&pe[1],image[1],pe[1].image_size,bases[1],pe[1].entry,&entry)==WCON_PE_OK);
    printf("ENTRY %x %x\n",pe[1].entry,entry);
    size_t bitmap_bytes=0;
    assert(wcon_pe_arm64ec_bitmap(modules,2,UINT64_C(0x500000000),NULL,0,&bitmap_bytes)==WCON_PE_CAPACITY && bitmap_bytes);
    unsigned char *bitmap=malloc(bitmap_bytes);assert(bitmap);memset(bitmap,0xa5,bitmap_bytes);
    assert(wcon_pe_arm64ec_bitmap(modules,2,UINT64_C(0x500000000),bitmap,bitmap_bytes-1,&bitmap_bytes)==WCON_PE_CAPACITY);
    for(size_t i=0;i<bitmap_bytes;++i)assert(bitmap[i]==0xa5);
    assert(wcon_pe_arm64ec_bitmap(modules,2,UINT64_C(0x500000000),image[0],bitmap_bytes,&bitmap_bytes)==WCON_PE_OVERLAP);
    assert(wcon_pe_arm64ec_bitmap(modules,2,UINT64_C(0x100000000),bitmap,bitmap_bytes,&bitmap_bytes)==WCON_PE_RANGE);
    assert(wcon_pe_arm64ec_bitmap(modules,2,UINT64_C(0x500000001),bitmap,bitmap_bytes,&bitmap_bytes)==WCON_PE_RANGE);
    for(size_t i=0;i<655360;++i)assert(bitmap[i]==0xa5);
    for(unsigned phase=0;phase<3;++phase) {
        unsigned active=2-phase;
        assert(wcon_pe_arm64ec_bitmap(modules,active,UINT64_C(0x500000000),bitmap,655360,&bitmap_bytes)==WCON_PE_OK);
        char path[4096];int n=snprintf(path,sizeof(path),"%s/bitmap-%u.bin",argv[4],active);assert(n>0 && (size_t)n<sizeof(path));
        FILE *f=fopen(path,"wb");assert(f);assert(fwrite(bitmap,1,bitmap_bytes,f)==bitmap_bytes && !fclose(f));
    }
    memset(bitmap,0xa5,bitmap_bytes);
    uint32_t cfg=pe[1].directories[10][0];size_t metadata=(size_t)(get64(image[1]+cfg+200)-bases[1]);
    uint32_t version=get32(image[1]+metadata);put32(image[1]+metadata,99);
    struct wcon_pe_ec_metadata unchanged;memset(&meta,0x55,sizeof(meta));unchanged=meta;
    assert(wcon_pe_arm64ec_metadata(&pe[1],image[1],pe[1].image_size,bases[1],&meta)==WCON_PE_FORMAT && !memcmp(&meta,&unchanged,sizeof(meta)));
    assert(wcon_pe_arm64ec_bitmap(modules,2,UINT64_C(0x500000000),bitmap,bitmap_bytes,&bitmap_bytes)==WCON_PE_FORMAT);
    for(size_t i=0;i<bitmap_bytes;++i)assert(bitmap[i]==0xa5);
    put32(image[1]+metadata,version);
    assert(wcon_pe_arm64ec_metadata(&pe[1],image[1],pe[1].image_size,bases[1],&meta)==WCON_PE_OK);
    uint32_t count=get32(image[1]+metadata+52);put32(image[1]+metadata+52,UINT32_MAX);
    assert(wcon_pe_arm64ec_metadata(&pe[1],image[1],pe[1].image_size,bases[1],&meta)==WCON_PE_RANGE);put32(image[1]+metadata+52,count);
    assert(wcon_pe_arm64ec_metadata(&pe[1],image[1],pe[1].image_size,bases[1],&meta)==WCON_PE_OK);
    assert(meta.redirection_count>1);uint32_t second=get32(image[1]+meta.redirections+8);
    put32(image[1]+meta.redirections+8,get32(image[1]+meta.redirections));
    assert(wcon_pe_arm64ec_metadata(&pe[1],image[1],pe[1].image_size,bases[1],&meta)==WCON_PE_FORMAT);put32(image[1]+meta.redirections+8,second);
    uint32_t destination=get32(image[1]+meta.redirections+4);put32(image[1]+meta.redirections+4,pe[1].image_size);
    assert(wcon_pe_arm64ec_metadata(&pe[1],image[1],pe[1].image_size,bases[1],&meta)==WCON_PE_RANGE);put32(image[1]+meta.redirections+4,destination);
    uint32_t code_length=get32(image[1]+meta.code_map+4);put32(image[1]+meta.code_map+4,UINT32_MAX);
    assert(wcon_pe_arm64ec_metadata(&pe[1],image[1],pe[1].image_size,bases[1],&meta)==WCON_PE_RANGE);put32(image[1]+meta.code_map+4,code_length);
    puts("PASS actual hybrid imports: missing dependency/small plan atomic refusal, auxiliary IAT retained, native entry redirections, malformed metadata refused (not executed)");
    free(bitmap);free(fixups);for(unsigned i=0;i<2;++i){free(before[i]);free(image[i]);free(files[i]);}
    return 0;
}
