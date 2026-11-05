/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#if !defined(__i386__)
#error This first Winsock resolver probe is Windows x86
#endif
static void fail(UINT code){ExitProcess(code);}
static char *append(char *p,const char *s){while(*s)*p++=*s++;return p;}
void mainCRTStartup(void)
{
    WSADATA data;if(WSAStartup(MAKEWORD(2,2),&data))fail(110);
    char hostname[256];if(gethostname(hostname,sizeof(hostname)) || !hostname[0])fail(111);
    ADDRINFOA hints={0},*result=NULL;hints.ai_family=AF_INET;hints.ai_socktype=SOCK_STREAM;hints.ai_protocol=IPPROTO_TCP;hints.ai_flags=AI_CANONNAME;
    if(getaddrinfo("example.com","443",&hints,&result) || !result)fail(112);
    unsigned count=0;
    for(ADDRINFOA *p=result;p;p=p->ai_next) {
        if(++count>16 || p->ai_family!=AF_INET || p->ai_socktype!=SOCK_STREAM || p->ai_protocol!=IPPROTO_TCP || p->ai_addrlen!=16 || !p->ai_addr)fail(113);
        const unsigned char *address=(const unsigned char *)p->ai_addr;
        if(address[2]!=1 || address[3]!=187 || !address[4] || address[4]==127 || address[4]>=224)fail(114);
    }
    freeaddrinfo(result);result=NULL;
    struct hostent *host=gethostbyname("example.com");
    if(!host || host->h_addrtype!=AF_INET || host->h_length!=4 || !host->h_addr_list || !host->h_addr_list[0])fail(115);
    hints.ai_flags=AI_NUMERICHOST|AI_NUMERICSERV;
    if(getaddrinfo("127.0.0.1","80",&hints,&result) || !result || !result->ai_addr)fail(116);
    const unsigned char *address=(const unsigned char *)result->ai_addr;
    if(address[2] || address[3]!=80 || address[4]!=127 || address[5] || address[6] || address[7]!=1)fail(117);
    freeaddrinfo(result);if(WSACleanup())fail(118);
    char line[384],*p=append(line,"[W-NET] x86 hostname=");p=append(p,hostname);
    p=append(p," dns=IPv4 numeric=1 cleanup=1 PASS\n");DWORD written=0;
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),line,(DWORD)(p-line),&written,NULL) || written!=(DWORD)(p-line))fail(119);
    ExitProcess(0);
}
