/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
/* Included only by the explicit BSP networking diagnostic profile. Calls use
 * the existing native bsdsocket provider, not another POSIX implementation. */
#include <sys/socket.h>
#include <netdb.h>
#include <proto/bsdsocket.h>
#include "../net/dns-wire.h"
struct Library *SocketBase;
static char native_hostname[256];
static uint32_t native_net_init(void)
{
    APTR mask=KrnAllocCPUMask();if(!mask)return 10055;
    KrnClearCPUMask(mask);KrnGetCPUMask(0,mask);
    int okay=SetTaskAffinity(NULL,mask);KrnFreeCPUMask(mask);
    if(!okay)return 10091;
    while(KrnGetCPUNumber()!=0)KrnSwitch();
    SocketBase=OpenLibrary((CONST_STRPTR)"bsdsocket.library",0);
    if(!SocketBase)return 10091;
    memset(native_hostname,0,sizeof(native_hostname));
    if(gethostname(native_hostname,sizeof(native_hostname)) || !native_hostname[0] ||
       !memchr(native_hostname,0,sizeof(native_hostname))) {
        CloseLibrary(SocketBase);SocketBase=NULL;return 10091;
    }
    bug("[WCONNET] native BSD provider ready cpu=0 hostname=%s; IPv4 resolver only\n",native_hostname);
    return 0;
}
static int numeric_ipv4(const char *name,unsigned char address[4])
{
    for(unsigned part=0;part<4;++part) {
        unsigned value=0,digits=0;
        while(*name>='0' && *name<='9') {
            value=value*10+(unsigned)(*name++-'0');if(++digits>3 || value>255)return 0;
        }
        if(!digits || (part==3?*name!=0:*name!='.'))return 0;
        address[part]=(unsigned char)value;if(part!=3)++name;
    }
    return 1;
}
static uint32_t native_ipv4(const char *name,unsigned present,const struct pom_dns_hints *hints,
    struct pom_dns_ipv4 *result)
{
    memset(result,0,sizeof(*result));
    if(!present) {
        result->count=1;if(!(hints->flags&1)){result->addresses[0][0]=127;result->addresses[0][3]=1;}
        return 0;
    }
    if(numeric_ipv4(name,result->addresses[0])) {
        result->count=1;size_t n=strlen(name);memcpy(result->canonical,name,n+1);return 0;
    }
    if(hints->flags&4)return 11001;
    if(!SocketBase || KrnGetCPUNumber()!=0)return 10091;
    struct hostent *host=gethostbyname(name);
    if(!host || host->h_addrtype!=AF_INET || host->h_length!=4 || !host->h_addr_list)return 11001;
    for(unsigned i=0;host->h_addr_list[i];++i) {
        if(i==POM_DNS_ADDR_LIMIT)return 10055;
        memcpy(result->addresses[i],host->h_addr_list[i],4);++result->count;
    }
    if(!result->count)return 11001;
    const char *canonical=host->h_name?host->h_name:name;size_t n=0;
    while(n<sizeof(result->canonical) && canonical[n])++n;
    if(n==sizeof(result->canonical))return 10022;
    memcpy(result->canonical,canonical,n+1);return 0;
}
static uint32_t native_service_port(const char *service,unsigned present,const struct pom_dns_hints *hints,uint16_t *port)
{
    *port=0;if(!present || !*service)return 0;
    uint32_t value=0;const char *p=service;
    while(*p>='0' && *p<='9') {value=value*10+(unsigned)(*p++-'0');if(value>65535)return 10109;}
    if(!*p){*port=(uint16_t)value;return 0;}
    if(hints->flags&8)return 11001;
    if(!SocketBase || KrnGetCPUNumber()!=0)return 10091;
    struct servent *entry=getservbyname(service,hints->socktype==2 || hints->protocol==17?"udp":"tcp");
    if(!entry)return 10109;
    const unsigned char *bytes=(const unsigned char *)&entry->s_port;
    *port=(uint16_t)((unsigned)bytes[0]<<8|bytes[1]);return 0;
}
static uint32_t native_dns_blob(unsigned code,unsigned bits,uint64_t base,const char *node,unsigned node_present,
    const char *service,unsigned service_present,const struct pom_dns_hints *hints,unsigned char **blob,uint32_t *length)
{
    *blob=NULL;*length=0;
    if(!SocketBase || KrnGetCPUNumber()!=0)return 10091;
    if(code==3) {
        size_t bytes=strlen(native_hostname)+1;unsigned char *copy=malloc(bytes);
        if(!copy)return 10055;memcpy(copy,native_hostname,bytes);*blob=copy;*length=(uint32_t)bytes;return 0;
    }
    if(code!=0 && code!=2)return 10045; /* Reverse/nameinfo not admitted. */
    if(!node_present && !service_present)return 11001;
    struct pom_dns_ipv4 result;struct pom_dns_hints effective=*hints;
    if(code==2){memset(&effective,0,sizeof(effective));effective.family=2;}
    if(effective.family && effective.family!=2)return 10047;
    if(effective.flags&~0x40fu)return 10022;
    uint32_t status=native_ipv4(node,node_present,&effective,&result);if(status)return status;
    uint16_t port=0;if(code==0 && (status=native_service_port(service,service_present,&effective,&port)))return status;
    size_t needed=0;
    status=code==2?pom_dns_hostent(bits,base,&result,NULL,0,&needed):
        pom_dns_addrinfo(bits,base,&effective,port,&result,NULL,0,&needed);
    if(status!=122)return status;
    if(!needed || needed>65536)return 10055;
    unsigned char *copy=malloc(needed);if(!copy)return 10055;
    status=code==2?pom_dns_hostent(bits,base,&result,copy,needed,&needed):
        pom_dns_addrinfo(bits,base,&effective,port,&result,copy,needed,&needed);
    if(status){free(copy);return status;}
    *blob=copy;*length=(uint32_t)needed;return 0;
}
