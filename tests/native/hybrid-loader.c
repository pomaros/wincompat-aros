/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "image.h"
#include "hybrid-oracle.h"
extern const unsigned char RawHybrid[],RawHybridEnd[],RawTranslator[],RawTranslatorEnd[],RawECBitmap[],RawECBitmapEnd[];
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
    CHECK(wcon_pe_materialize_arm64ec(&pe,image,pe.image_size,EC_NTDLL_BASE,scratch,scratch_bytes,&needed)==WCON_PE_OK);
    struct wcon_pe graph_pe[2];
    CHECK(wcon_pe_arm64ec_view(&pe,image,pe.image_size,EC_NTDLL_BASE,&graph_pe[0])==WCON_PE_OK);
    CHECK(wcon_pe_open_machine(RawTranslator,RawTranslatorEnd-RawTranslator,WCON_PE_ARM64EC,&graph_pe[1])==WCON_PE_OK);
    unsigned char *translator=malloc(graph_pe[1].image_size);CHECK(translator);
    CHECK(wcon_pe_materialize(&graph_pe[1],translator,graph_pe[1].image_size,EC_TRANSLATOR_BASE)==WCON_PE_OK);
    struct wcon_pe_ec_metadata meta;
    CHECK(wcon_pe_arm64ec_metadata(&graph_pe[1],translator,graph_pe[1].image_size,EC_TRANSLATOR_BASE,&meta)==WCON_PE_OK);
    const size_t auxiliary_bytes=(EC_ORACLE_IMPORTS+1)*8;
    CHECK(meta.auxiliary_iat && meta.auxiliary_iat<=graph_pe[1].image_size && auxiliary_bytes<=graph_pe[1].image_size-meta.auxiliary_iat);
    CHECK(meta.auxiliary_iat_copy && meta.auxiliary_iat_copy<=graph_pe[1].image_size && auxiliary_bytes<=graph_pe[1].image_size-meta.auxiliary_iat_copy);
    unsigned char auxiliary[(EC_ORACLE_IMPORTS+1)*8],copy[(EC_ORACLE_IMPORTS+1)*8];
    memcpy(auxiliary,translator+meta.auxiliary_iat,auxiliary_bytes);memcpy(copy,translator+meta.auxiliary_iat_copy,auxiliary_bytes);
    struct wcon_pe_module modules[2]={{"ntdll.dll",&graph_pe[0],image,pe.image_size,EC_NTDLL_BASE},
        {"box64ec.dll",&graph_pe[1],translator,graph_pe[1].image_size,EC_TRANSLATOR_BASE}};
    struct wcon_pe_fixup fixups[EC_ORACLE_IMPORTS];size_t used=0;
    CHECK(wcon_pe_bind_imports(modules,2,fixups,EC_ORACLE_IMPORTS,&used)==WCON_PE_OK && used==EC_ORACLE_IMPORTS);
    for(unsigned i=0;i<EC_ORACLE_IMPORTS;++i)CHECK(read64(translator+ECOracleIAT[i].rva)==ECOracleIAT[i].value);
    CHECK(!memcmp(auxiliary,translator+meta.auxiliary_iat,auxiliary_bytes) && !memcmp(copy,translator+meta.auxiliary_iat_copy,auxiliary_bytes));
    for(unsigned i=0;i<EC_ORACLE_ENTRIES;++i) {
        uint32_t source=graph_pe[1].entry,target;
        if(i+1<EC_ORACLE_ENTRIES) {
            struct wcon_pe_export symbol;
            CHECK(wcon_pe_find_export(&graph_pe[1],translator,graph_pe[1].image_size,ECOracleEntries[i].name,&symbol)==WCON_PE_OK && !symbol.forwarder);
            source=symbol.rva;
        }
        CHECK(source==ECOracleEntries[i].source);
        CHECK(wcon_pe_arm64ec_redirect(&graph_pe[1],translator,graph_pe[1].image_size,EC_TRANSLATOR_BASE,source,&target)==WCON_PE_OK && target==ECOracleEntries[i].target);
    }
    size_t bitmap_bytes=0;
    CHECK(wcon_pe_arm64ec_bitmap(modules,2,EC_BITMAP_LIMIT,NULL,0,&bitmap_bytes)==WCON_PE_CAPACITY);
    CHECK(bitmap_bytes==(size_t)(RawECBitmapEnd-RawECBitmap));
    void *bitmap=malloc(bitmap_bytes);CHECK(bitmap);
    CHECK(wcon_pe_arm64ec_bitmap(modules,2,EC_BITMAP_LIMIT,bitmap,bitmap_bytes,&bitmap_bytes)==WCON_PE_OK);
    CHECK(!memcmp(bitmap,RawECBitmap,bitmap_bytes));
    free(bitmap);free(translator);free(scratch);free(image);free(original);
    printf("[HYBRIDNATIVE] PASS projection=1 relocations=%u bases=2 unchanged_bytes=1 imports=%u entry_checks=%u auxiliary_iat_preserved=1 bitmap=1 buffers_freed=5 windows_executed=0\n",(unsigned)HYBRID_ORACLE_COUNT,(unsigned)EC_ORACLE_IMPORTS,(unsigned)EC_ORACLE_ENTRIES);
    return 0;
}
