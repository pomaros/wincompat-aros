/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#if !defined(__i386__)
#error This Winsock refusal probe is Windows x86
#endif
void mainCRTStartup(void)
{
    WSADATA data;
    if(WSAStartup(MAKEWORD(2,2),&data))ExitProcess(130);
    char small[1]={0x55};
    if(gethostname(small,1)!=SOCKET_ERROR || WSAGetLastError()!=WSAEFAULT || small[0]!=0x55)
        ExitProcess(131);
    ADDRINFOA hints={0},*result=NULL;
    hints.ai_family=AF_INET6;hints.ai_socktype=SOCK_STREAM;hints.ai_protocol=IPPROTO_TCP;
    hints.ai_flags=AI_NUMERICHOST|AI_NUMERICSERV;
    if(getaddrinfo("::1","80",&hints,&result)!=WSAEAFNOSUPPORT || result)ExitProcess(132);
    hints.ai_family=AF_INET;hints.ai_flags=AI_NUMERICHOST|AI_NUMERICSERV;
    if(getaddrinfo("not-a-number.invalid","80",&hints,&result)!=WSAHOST_NOT_FOUND || result)
        ExitProcess(133);
    char long_name[129];
    for(unsigned i=0;i<128;++i)long_name[i]='a';
    long_name[128]=0;
    if(getaddrinfo(long_name,"80",&hints,&result)!=WSAEINVAL || result)ExitProcess(134);
    hints.ai_flags=AI_NUMERICHOST|AI_NUMERICSERV;
    if(getaddrinfo("127.0.0.1","80",&hints,&result) || !result)ExitProcess(135);
    freeaddrinfo(result);
    if(WSACleanup())ExitProcess(136);
    static const char line[]="[W-NET] x86 short=1 ipv6=refused numeric=refused long=refused recovery=1 PASS\n";
    DWORD written=0;
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),line,sizeof(line)-1,&written,NULL) ||
       written!=sizeof(line)-1)ExitProcess(137);
    ExitProcess(0);
}
