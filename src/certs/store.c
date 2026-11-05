/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "store.h"
#include <stdlib.h>
#include <string.h>
static const char begin_marker[]="-----BEGIN CERTIFICATE-----";
static const char end_marker[]="-----END CERTIFICATE-----";
static const unsigned char *find(const unsigned char *p,size_t n,const char *marker)
{
    size_t m=strlen(marker);
    for(size_t i=0;m<=n && i<=n-m;++i)if(!memcmp(p+i,marker,m))return p+i;
    return NULL;
}
static int digit(unsigned char c)
{
    if(c>='A' && c<='Z')return c-'A';
    if(c>='a' && c<='z')return c-'a'+26;
    if(c>='0' && c<='9')return c-'0'+52;
    return c=='+'?62:c=='/'?63:c=='='?64:-1;
}
static int der_container(const unsigned char *p,size_t n)
{
    if(n<3 || p[0]!=0x30)return 0;
    size_t prefix=2,length=p[1];
    if(length&128) {
        size_t bytes=length&127;
        if(!bytes || bytes>3 || bytes>n-2 || !p[2])return 0;
        prefix+=bytes;length=0;
        for(size_t i=0;i<bytes;++i)length=(length<<8)|p[2+i];
        if(length<128)return 0;
    }
    return length && length==n-prefix;
}
static int decode(const unsigned char *p,size_t n,unsigned char *out,size_t *used)
{
    unsigned q[4],count=0,padded=0;size_t length=0;
    for(size_t i=0;i<n;++i) {
        unsigned char c=p[i];if(c==' ' || c=='\t' || c=='\r' || c=='\n')continue;
        int d=digit(c);if(d<0 || padded)return POM_CERT_FORMAT;
        q[count++]=(unsigned)d;if(count!=4)continue;count=0;
        if(q[0]>=64 || q[1]>=64 || (q[2]==64 && q[3]!=64))return POM_CERT_FORMAT;
        size_t bytes=q[2]==64?1:q[3]==64?2:3;
        if((bytes==1 && (q[1]&15)) || (bytes==2 && (q[2]&3)))return POM_CERT_FORMAT;
        if(length>POM_CERTS_CERT_LIMIT-bytes)return POM_CERT_CAPACITY;
        out[length++]=(unsigned char)((q[0]<<2)|(q[1]>>4));
        if(bytes>1)out[length++]=(unsigned char)((q[1]<<4)|(q[2]>>2));
        if(bytes>2)out[length++]=(unsigned char)((q[2]<<6)|q[3]);
        padded=bytes!=3;
    }
    if(count || !der_container(out,length))return POM_CERT_FORMAT;
    *used=length;return POM_CERT_OK;
}
void pom_certs_destroy(struct pom_cert_store *store)
{
    if(!store)return;
    for(size_t i=0;i<store->count;++i)free(store->certs[i].bytes);
    free(store->certs);memset(store,0,sizeof(*store));
}
int pom_certs_load(struct pom_cert_store *store,const void *input,size_t length)
{
    if(!store || (!input && length))return POM_CERT_FORMAT;
    if(length>POM_CERTS_INPUT_LIMIT)return POM_CERT_CAPACITY;
    struct pom_cert_store next={0};int status=POM_CERT_FORMAT;
    unsigned char *scratch=malloc(POM_CERTS_CERT_LIMIT);if(!scratch)return POM_CERT_ALLOC;
    const unsigned char *p=input;size_t left=length;
    while(left) {
        const unsigned char *start=find(p,left,begin_marker);if(!start)break;
        size_t skipped=(size_t)(start-p)+sizeof(begin_marker)-1;
        p+=skipped;left-=skipped;
        status=POM_CERT_FORMAT;
        const unsigned char *end=find(p,left,end_marker);if(!end)goto failed;
        size_t bytes=0;status=decode(p,(size_t)(end-p),scratch,&bytes);if(status)goto failed;
        if(next.count==POM_CERTS_COUNT_LIMIT){status=POM_CERT_CAPACITY;goto failed;}
        void *grown=realloc(next.certs,(next.count+1)*sizeof(*next.certs));
        if(!grown){status=POM_CERT_ALLOC;goto failed;}next.certs=grown;
        unsigned char *copy=malloc(bytes);if(!copy){status=POM_CERT_ALLOC;goto failed;}
        memcpy(copy,scratch,bytes);next.certs[next.count++]=(struct pom_cert_blob){copy,bytes};
        skipped=(size_t)(end-p)+sizeof(end_marker)-1;p+=skipped;left-=skipped;
    }
    if(!next.count){status=POM_CERT_FORMAT;goto failed;}
    free(scratch);pom_certs_destroy(store);*store=next;return POM_CERT_OK;
failed:free(scratch);pom_certs_destroy(&next);return status;
}
