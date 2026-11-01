/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "image.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void dump(const char *directory,const char *phase,unsigned index,const void *data,size_t bytes)
{
    char path[4096];int n=snprintf(path,sizeof(path),"%s/%s-%u.bin",directory,phase,index);assert(n>0 && (size_t)n<sizeof(path));
    FILE *f=fopen(path,"wb");assert(f);assert(fwrite(data,1,bytes,f)==bytes && !fclose(f));
}
int main(int argc,char **argv)
{
    assert(argc==7);
    const char *names[]={"console.exe","ntdll.dll","kernel32.dll","kernelbase.dll","box64ec.dll"};
    const uint16_t kinds[]={WCON_PE_AMD64,WCON_PE_ARM64X,WCON_PE_ARM64X,WCON_PE_ARM64X,WCON_PE_ARM64EC};
    const uint64_t bases[]={UINT64_C(0x204000000),UINT64_C(0x200000000),UINT64_C(0x208000000),UINT64_C(0x20c000000),UINT64_C(0x210000000)};
    struct wcon_pe pe[5];struct wcon_pe_module modules[5];unsigned char *files[5],*images[5];
    for(unsigned i=0;i<5;++i) {
        FILE *f=fopen(argv[1+i],"rb");assert(f);assert(!fseek(f,0,SEEK_END));long bytes=ftell(f);assert(bytes>0);rewind(f);
        files[i]=malloc((size_t)bytes);assert(files[i]);assert(fread(files[i],1,(size_t)bytes,f)==(size_t)bytes && !fclose(f));
        struct wcon_pe source;assert(wcon_pe_open_machine(files[i],(size_t)bytes,kinds[i],&source)==WCON_PE_OK);
        images[i]=malloc(source.image_size);assert(images[i]);
        if(kinds[i]==WCON_PE_ARM64X) {
            size_t needed=0;assert(wcon_pe_materialize_arm64ec(&source,images[i],source.image_size,bases[i],NULL,0,&needed)==WCON_PE_CAPACITY);
            void *scratch=malloc(needed);assert(scratch);
            assert(wcon_pe_materialize_arm64ec(&source,images[i],source.image_size,bases[i],scratch,needed,&needed)==WCON_PE_OK);free(scratch);
            assert(wcon_pe_arm64ec_view(&source,images[i],source.image_size,bases[i],&pe[i])==WCON_PE_OK);
        } else {
            pe[i]=source;assert(wcon_pe_materialize(&pe[i],images[i],pe[i].image_size,bases[i])==WCON_PE_OK);
        }
        modules[i]=(struct wcon_pe_module){names[i],&pe[i],images[i],pe[i].image_size,bases[i]};
        dump(argv[6],"before",i,images[i],pe[i].image_size);
    }
    struct wcon_pe_fixup *fixups=calloc(16384,sizeof(*fixups));assert(fixups);size_t used=0;
    int result=wcon_pe_bind_imports(modules,5,fixups,16384,&used);
    if(result){fprintf(stderr,"actual full graph bind error=%d\n",result);return 1;}
    unsigned application=0;
    for(size_t i=0;i<used;++i) {
        printf("IAT %zu %x %llx\n",fixups[i].module,fixups[i].rva,(unsigned long long)fixups[i].value);
        application+=fixups[i].module==0;
    }
    assert(application==13);
    for(unsigned i=0;i<5;++i)dump(argv[6],"after",i,images[i],pe[i].image_size);
    size_t needed=0;assert(wcon_pe_arm64ec_bitmap(modules,5,UINT64_C(0x500000000),NULL,0,&needed)==WCON_PE_CAPACITY);
    unsigned char *bitmap=malloc(needed);assert(bitmap);
    assert(wcon_pe_arm64ec_bitmap(modules,5,UINT64_C(0x500000000),bitmap,needed,&needed)==WCON_PE_OK);
    dump(argv[6],"bitmap",5,bitmap,needed);free(bitmap);free(fixups);
    for(unsigned i=0;i<5;++i){free(images[i]);free(files[i]);}
    printf("PASS complete x64 console graph modules=5 imports=%zu application=13 bitmap=1 (not executed)\n",used);
    return 0;
}
