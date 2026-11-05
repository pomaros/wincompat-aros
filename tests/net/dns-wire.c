/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "../../src/net/dns-wire.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint64_t get(const unsigned char *p,unsigned n)
{uint64_t v=0;for(unsigned i=0;i<n;++i)v|=(uint64_t)p[i]<<(8*i);return v;}
int main(void)
{
    struct pom_dns_ipv4 result={.count=2,.addresses={{192,0,2,1},{192,0,2,2}},.canonical="fixture.invalid"};
    struct pom_dns_hints hints={2,2,1,6};unsigned char out[2048];size_t needed=0;
    for(unsigned bits=32;bits<=64;bits+=32) {
        uint64_t base=bits==32?0x10000000:0x1000000000ull;
        size_t header=bits==32?32:48;unsigned pointer=bits/8;
        memset(out,0xcc,sizeof(out));
        assert(pom_dns_addrinfo(bits,base,&hints,443,&result,out,1,&needed)==122);
        for(unsigned i=0;i<sizeof(out);++i)assert(out[i]==0xcc);
        assert(!pom_dns_addrinfo(bits,base,&hints,443,&result,out,sizeof(out),&needed));
        assert(get(out+4,4)==2 && get(out+8,4)==1 && get(out+12,4)==6);
        assert(get(out+16,pointer)==16);
        uint64_t canon=get(out+(bits==32?20:24),pointer),addr=get(out+(bits==32?24:32),pointer);
        assert(canon>=base && canon-base<needed && !strcmp((char *)out+(canon-base),"fixture.invalid"));
        assert(addr==base+2*header && out[addr-base+2]==1 && out[addr-base+3]==187);
        assert(!memcmp(out+(addr-base)+4,result.addresses[0],4));
        assert(get(out+(bits==32?28:40),pointer)==base+header);
        assert(!get(out+header+(bits==32?28:40),pointer));
        assert(!pom_dns_hostent(bits,base,&result,out,sizeof(out),&needed));
        uint64_t aliases=get(out+pointer,pointer),list=get(out+(bits==32?12:24),pointer);
        assert(!get(out+(aliases-base),pointer));assert(get(out+2*pointer,2)==2 && get(out+2*pointer+2,2)==4);
        for(unsigned i=0;i<2;++i){uint64_t address=get(out+(list-base)+i*pointer,pointer);assert(!memcmp(out+(address-base),result.addresses[i],4));}
        assert(!get(out+(list-base)+2*pointer,pointer));
    }
    memset(out,0xcc,sizeof(out));
    assert(pom_dns_addrinfo(32,0xfffffff0,&hints,443,&result,out,sizeof(out),&needed)==10014);
    assert(pom_dns_addrinfo(64,UINT64_MAX-15,&hints,443,&result,out,sizeof(out),&needed)==10014);
    hints.family=23;assert(pom_dns_addrinfo(32,0x10000000,&hints,443,&result,out,sizeof(out),&needed)==10047);
    for(unsigned i=0;i<sizeof(out);++i)assert(out[i]==0xcc);
    hints=(struct pom_dns_hints){0,0,0,0};assert(!pom_dns_addrinfo(32,0x10000000,&hints,80,&result,out,sizeof(out),&needed));
    assert(get(out+8,4)==1 && get(out+32+8,4)==2);
    result.count=17;assert(pom_dns_hostent(32,0x10000000,&result,out,sizeof(out),&needed)==10055);
    puts("HOST_DNS_WINDOWS_LAYOUT_PASS_NOT_RESOLVED");return 0;
}
