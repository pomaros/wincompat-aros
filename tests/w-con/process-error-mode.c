/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winternl.h>
void mainCRTStartup(void)
{
    UINT initial=GetErrorMode();
    if(initial || SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX)!=initial)ExitProcess(271);
    if(GetErrorMode()!=(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX))ExitProcess(272);
    if(SetErrorMode(SEM_NOOPENFILEERRORBOX)!=(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX) ||
       GetErrorMode()!=SEM_NOOPENFILEERRORBOX)ExitProcess(273);
    ULONG value=0xdeadbeef,needed=0;
    if(NtSetInformationProcess(GetCurrentProcess(),ProcessDefaultHardErrorMode,&value,3)!=(NTSTATUS)0xc000000d ||
       GetErrorMode()!=SEM_NOOPENFILEERRORBOX)ExitProcess(274);
    if(NtSetInformationProcess((HANDLE)(ULONG_PTR)0x1234,ProcessDefaultHardErrorMode,&value,4)!=(NTSTATUS)0xc0000008 ||
       GetErrorMode()!=SEM_NOOPENFILEERRORBOX)ExitProcess(275);
    if(NtQueryInformationProcess(GetCurrentProcess(),ProcessDefaultHardErrorMode,&value,3,&needed)!=(NTSTATUS)0xc0000004 ||
       needed!=4 || value!=0xdeadbeef)ExitProcess(276);
    if(SetErrorMode(initial)!=SEM_NOOPENFILEERRORBOX || GetErrorMode()!=initial)ExitProcess(277);
    static const char text[]="[W-ERRMODE] get=1 set=1 previous=1 refusals=1 restore=1 PASS\n";DWORD written=0;
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),text,sizeof(text)-1,&written,NULL) || written!=sizeof(text)-1)ExitProcess(278);
    ExitProcess(0);
}
