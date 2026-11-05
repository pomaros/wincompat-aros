/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winternl.h>
void mainCRTStartup(void)
{
    HANDLE h=0;ULONG required=0;unsigned char bytes[80];
    if(NtOpenProcessToken((HANDLE)-1,TOKEN_QUERY,&h) || !h)ExitProcess(170);
    if(NtQueryInformationToken(h,TokenUser,bytes,0,&required)!=(NTSTATUS)0xc0000023 || required!=36)ExitProcess(171);
    if(NtQueryInformationToken(h,TokenUser,bytes,sizeof(bytes),&required) || required!=36)ExitProcess(172);
    TOKEN_USER *u=(TOKEN_USER *)bytes;SID *sid=u->User.Sid;
    if((unsigned char *)sid!=bytes+8 || u->User.Attributes || sid->Revision!=1 || sid->SubAuthorityCount!=5 ||
       sid->IdentifierAuthority.Value[5]!=5 || sid->SubAuthority[0]!=21 || sid->SubAuthority[1] ||
       sid->SubAuthority[2] || sid->SubAuthority[3] || sid->SubAuthority[4]!=1000)ExitProcess(173);
    HANDLE stale=h;if(NtClose(h))ExitProcess(174);
    if(NtQueryInformationToken(stale,TokenUser,bytes,sizeof(bytes),&required)!=(NTSTATUS)0xc0000008)ExitProcess(175);
    h=0;if(NtOpenProcessToken((HANDLE)-1,TOKEN_ADJUST_PRIVILEGES,&h)!=(NTSTATUS)0xc0000022 || h)ExitProcess(176);
    if(NtOpenProcessToken((HANDLE)-1,0,&h) || !h)ExitProcess(177);
    if(NtQueryInformationToken(h,TokenUser,bytes,sizeof(bytes),&required)!=(NTSTATUS)0xc0000022 || NtClose(h))ExitProcess(178);
    static const char line[]="[W-TOKEN] x86 query=1 sid=1 rights=1 close=1 stale=1 PASS\n";DWORD written=0;
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),line,sizeof(line)-1,&written,NULL) || written!=sizeof(line)-1)ExitProcess(179);
    ExitProcess(0);
}
