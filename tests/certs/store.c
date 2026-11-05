/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "../../src/certs/store.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv)
{
    assert(argc==3);FILE *in=fopen(argv[1],"rb");assert(in);
    assert(!fseek(in,0,SEEK_END));long size=ftell(in);assert(size>0);
    rewind(in);unsigned char *bytes=malloc((size_t)size);assert(bytes);
    assert(fread(bytes,1,(size_t)size,in)==(size_t)size && !fclose(in));
    struct pom_cert_store store={0};assert(!pom_certs_load(&store,bytes,(size_t)size));
    size_t count=store.count;assert(count && count<=POM_CERTS_COUNT_LIMIT);
    unsigned char *identity=store.certs[0].bytes;
    const char *bad[]={"", "-----BEGIN CERTIFICATE-----\nAQID\n-----END CERTIFICATE-----",
        "-----BEGIN CERTIFICATE-----\nMAE=\n-----END CERTIFICATE-----",
        "-----BEGIN CERTIFICATE-----\nMAMCAQE=Z\n-----END CERTIFICATE-----",
        "-----BEGIN CERTIFICATE-----\nMAMCAQE="};
    for(size_t i=0;i<sizeof(bad)/sizeof(*bad);++i) {
        assert(pom_certs_load(&store,bad[i],strlen(bad[i]))==POM_CERT_FORMAT);
        assert(store.count==count && store.certs[0].bytes==identity);
    }
    /* A good prefix must not turn a malformed later block into success. */
    size_t suffix=strlen(bad[4]);unsigned char *mixed=malloc((size_t)size+suffix);assert(mixed);
    memcpy(mixed,bytes,(size_t)size);memcpy(mixed+size,bad[4],suffix);
    assert(pom_certs_load(&store,mixed,(size_t)size+suffix)==POM_CERT_FORMAT);free(mixed);
    assert(store.count==count && store.certs[0].bytes==identity);
    const char *unit="-----BEGIN CERTIFICATE-----\nMAMCAQE=\n-----END CERTIFICATE-----\n";
    size_t unit_bytes=strlen(unit),many_bytes=unit_bytes*(POM_CERTS_COUNT_LIMIT+1);
    unsigned char *many=malloc(many_bytes);assert(many);
    for(size_t i=0;i<POM_CERTS_COUNT_LIMIT+1;++i)memcpy(many+i*unit_bytes,unit,unit_bytes);
    assert(pom_certs_load(&store,many,many_bytes)==POM_CERT_CAPACITY);free(many);
    assert(store.count==count && store.certs[0].bytes==identity);
    assert(pom_certs_load(&store,bytes,POM_CERTS_INPUT_LIMIT+1)==POM_CERT_CAPACITY);
    assert(store.count==count && store.certs[0].bytes==identity);
    memset(bytes,0,(size_t)size);free(bytes); /* store owns independent bytes */
    for(size_t i=0;i<count;++i) {
        char path[4096];int n=snprintf(path,sizeof(path),"%s/cert-%03zu.der",argv[2],i);
        assert(n>0 && (size_t)n<sizeof(path));FILE *out=fopen(path,"wb");assert(out);
        assert(fwrite(store.certs[i].bytes,1,store.certs[i].length,out)==store.certs[i].length && !fclose(out));
    }
    pom_certs_destroy(&store);assert(!store.certs && !store.count);pom_certs_destroy(&store);
    printf("HOST_CERT_PEM_PASS_NOT_TRUST_VALIDATED count=%zu\n",count);return 0;
}
