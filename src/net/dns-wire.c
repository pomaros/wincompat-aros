/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "dns-wire.h"
#include <string.h>
#define INVALID 10022u
#define FAULT 10014u
static void put(unsigned char *p,uint64_t value,unsigned bytes)
{for(unsigned i=0;i<bytes;++i)p[i]=(unsigned char)(value>>(8*i));}
static size_t name_length(const char s[256])
{size_t n=0;while(n<256 && s[n])++n;return n;}
static uint32_t destination(unsigned bits,uint64_t base,size_t bytes,void *out,size_t capacity,size_t *needed)
{
    if(!needed || (bits!=32 && bits!=64))return INVALID;
    if(bytes>UINT64_MAX-base || (bits==32 && (base>UINT32_MAX || bytes>UINT64_C(0x100000000)-base)))return FAULT;
    *needed=bytes;
    if(capacity<bytes)return 122;
    if(!out || !base)return FAULT;
    return 0;
}
uint32_t pom_dns_addrinfo(unsigned bits,uint64_t base,const struct pom_dns_hints *input,uint16_t port,
    const struct pom_dns_ipv4 *source,void *out,size_t capacity,size_t *needed)
{
    if(!input || !source || !needed || (bits!=32 && bits!=64))return INVALID;
    struct pom_dns_hints hints=*input;struct pom_dns_ipv4 result=*source;
    if(hints.family && hints.family!=2)return 10047;
    if(hints.flags&~0x40fu)return INVALID;
    if(hints.socktype>2)return 10044;
    if(hints.protocol && hints.protocol!=6 && hints.protocol!=17)return 10043;
    if((hints.socktype==1 && hints.protocol==17) || (hints.socktype==2 && hints.protocol==6))return INVALID;
    if(!result.count)return 11001;
    if(result.count>POM_DNS_ADDR_LIMIT)return 10055;
    size_t name=name_length(result.canonical);if(name==256)return INVALID;
    unsigned variants=(!hints.socktype && !hints.protocol)?2:1;
    size_t count=result.count*variants,header=bits==32?32:48;
    size_t address=count*header,canon=address+count*16;
    size_t bytes=canon+((hints.flags&2)?name+1:0);
    uint32_t status=destination(bits,base,bytes,out,capacity,needed);if(status)return status;
    memset(out,0,bytes);unsigned char *p=out;
    for(size_t i=0;i<count;++i) {
        unsigned char *node=p+i*header,*sock=p+address+i*16;
        unsigned type=hints.socktype?hints.socktype:hints.protocol==17?2:hints.protocol==6?1:(unsigned)(i%variants)+1;
        put(node,hints.flags,4);put(node+4,2,4);put(node+8,type,4);put(node+12,type==1?6:17,4);
        put(node+16,16,bits==32?4:8);
        if(!i && (hints.flags&2))put(node+(bits==32?20:24),base+canon,bits/8);
        put(node+(bits==32?24:32),base+address+i*16,bits/8);
        if(i+1<count)put(node+(bits==32?28:40),base+(i+1)*header,bits/8);
        put(sock,2,2);sock[2]=(unsigned char)(port>>8);sock[3]=(unsigned char)port;
        memcpy(sock+4,result.addresses[i/variants],4);
    }
    if(hints.flags&2)memcpy(p+canon,result.canonical,name+1);
    return 0;
}
uint32_t pom_dns_hostent(unsigned bits,uint64_t base,const struct pom_dns_ipv4 *source,
    void *out,size_t capacity,size_t *needed)
{
    if(!source || !needed || (bits!=32 && bits!=64))return INVALID;
    struct pom_dns_ipv4 result=*source;
    if(!result.count)return 11001;if(result.count>POM_DNS_ADDR_LIMIT)return 10055;
    size_t name=name_length(result.canonical);if(name==256)return INVALID;
    size_t pointer=bits/8,header=bits==32?16:32;
    size_t aliases=header,addresses=aliases+pointer,data=addresses+(result.count+1)*pointer;
    size_t canon=data+result.count*4,bytes=canon+name+1;
    uint32_t status=destination(bits,base,bytes,out,capacity,needed);if(status)return status;
    memset(out,0,bytes);unsigned char *p=out;
    put(p,base+canon,(unsigned)pointer);put(p+pointer,base+aliases,(unsigned)pointer);
    put(p+2*pointer,2,2);put(p+2*pointer+2,4,2);
    put(p+(bits==32?12:24),base+addresses,(unsigned)pointer);
    for(size_t i=0;i<result.count;++i) {
        put(p+addresses+i*pointer,base+data+i*4,(unsigned)pointer);
        memcpy(p+data+i*4,result.addresses[i],4);
    }
    memcpy(p+canon,result.canonical,name+1);return 0;
}
