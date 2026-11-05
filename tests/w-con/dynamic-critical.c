/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
void mainCRTStartup(void)
{
    HMODULE kernel=GetModuleHandleA("kernel32.dll");
    if(!kernel){DWORD error=GetLastError();ExitProcess((GetModuleHandleW(L"kernel32.dll")?0x50000u:0x10000u)|error);}
    HMODULE ntdll=GetModuleHandleA("ntdll.dll");
    if(!ntdll){DWORD error=GetLastError();ExitProcess((GetModuleHandleW(L"ntdll.dll")?0x60000u:0x20000u)|error);}
    FARPROC native=GetProcAddress(ntdll,"RtlTryEnterCriticalSection");
    if(!native)ExitProcess(0x30000u|GetLastError());
    FARPROC forwarded=GetProcAddress(kernel,"TryEnterCriticalSection");
    if(!forwarded)ExitProcess(0x40000u|GetLastError());
    if(forwarded!=native)ExitProcess(201);
    CRITICAL_SECTION cs;InitializeCriticalSection(&cs);
    BOOL (WINAPI *try_enter)(CRITICAL_SECTION *)=(void *)forwarded;
    if(!try_enter(&cs) || cs.RecursionCount!=1 || !try_enter(&cs) || cs.RecursionCount!=2)ExitProcess(202);
    LeaveCriticalSection(&cs);LeaveCriticalSection(&cs);DeleteCriticalSection(&cs);
    static const char text[]="[W-DYN] module=1 forward=1 recursive=1 PASS\n";DWORD written=0;
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),text,sizeof(text)-1,&written,NULL) || written!=sizeof(text)-1)ExitProcess(203);
    ExitProcess(0);
}
