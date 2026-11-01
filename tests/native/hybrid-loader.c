/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "image.h"
#include "hybrid-oracle.h"
extern const unsigned char RawHybrid[],RawHybridEnd[];
#define CHECK(x) do {if(!(x)){printf("[HYBRIDNATIVE] FAIL line=%u\n",(unsigned)__LINE__);return 1;}}while(0)
static uint64_t read64(const unsigned char *p)
{ uint64_t value=0;for(unsigned i=0;i<8;++i)value|=(uint64_t)p[i]<<(i*8);return value; }
int main(void)
{
    struct wcon_pe pe;size_t needed=0;
    CHECK(wcon_pe_open(RawHybrid,RawHybridEnd-RawHybrid,&pe)==WCON_PE_ARCH);
    CHECK(wcon_pe_open_machine(RawHybrid,RawHybridEnd-RawHybrid,WCON_PE_ARM64X,&pe)==WCON_PE_OK);
    unsigned char *original=malloc(pe.image_size),*image=malloc(pe.image_size);
    CHECK(original && image);
    CHECK(wcon_pe_copy_arm64ec_image(&pe,original,pe.image_size)==WCON_PE_OK);
    CHECK(wcon_pe_materialize_arm64ec(&pe,image,pe.image_size,UINT64_C(0x200000000),NULL,0,&needed)==WCON_PE_CAPACITY && needed);
    void *scratch=malloc(needed);size_t scratch_bytes=needed;CHECK(scratch);
    for(unsigned run=0;run<2;++run) {
        uint64_t base=run?UINT64_C(0x100000000):UINT64_C(0x200000000);
        CHECK(wcon_pe_materialize_arm64ec(&pe,image,pe.image_size,base,scratch,scratch_bytes,&needed)==WCON_PE_OK);
        size_t previous=0;
        for(size_t i=0;i<HYBRID_ORACLE_COUNT;++i) {
            uint32_t at=HybridOracle[i].rva;CHECK(at>=previous && at<=pe.image_size-8);
            CHECK(!memcmp(original+previous,image+previous,at-previous));
            CHECK(read64(original+at)==HybridOracle[i].value);
            CHECK(read64(image+at)==HybridOracle[i].value+base-pe.preferred_base);
            previous=(size_t)at+8;
        }
        CHECK(!memcmp(original+previous,image+previous,pe.image_size-previous));
    }
    free(scratch);free(image);free(original);
    printf("[HYBRIDNATIVE] PASS projection=1 relocations=%u bases=2 unchanged_bytes=1 buffers_freed=3 windows_executed=0\n",(unsigned)HYBRID_ORACLE_COUNT);
    return 0;
}
