/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#if !defined(__i386__)
#error This first named-event public API probe is Windows x86
#endif
void mainCRTStartup(void)
{
    /* More than64 UTF16 units: the guest must send multiple owned fragments. */
    static const WCHAR local[]=L"Local\\{C15730E2-145C-4c5e-B005-3BC753F42475}-once-flagAROS-PUBLIC-PROBE";
    static const WCHAR bare[]=L"{C15730E2-145C-4c5e-B005-3BC753F42475}-once-flagAROS-PUBLIC-PROBE";
    if(OpenEventW(SYNCHRONIZE,FALSE,local) || GetLastError()!=ERROR_FILE_NOT_FOUND)ExitProcess(140);
    HANDLE first=CreateEventW(NULL,TRUE,FALSE,local);
    if(!first)ExitProcess(141);
    HANDLE second=CreateEventW(NULL,FALSE,TRUE,bare);
    if(!second || GetLastError()!=ERROR_ALREADY_EXISTS)ExitProcess(142);
    if(WaitForSingleObject(second,0)!=WAIT_TIMEOUT)ExitProcess(143);
    HANDLE reader=OpenEventW(SYNCHRONIZE,FALSE,bare);
    if(!reader || SetEvent(reader) || GetLastError()!=ERROR_ACCESS_DENIED)ExitProcess(144);
    if(!SetEvent(first) || WaitForSingleObject(reader,0)!=WAIT_OBJECT_0 ||
       WaitForSingleObject(second,0)!=WAIT_OBJECT_0)ExitProcess(145);
    if(!ResetEvent(second) || WaitForSingleObject(reader,0)!=WAIT_TIMEOUT)ExitProcess(146);
    if(!CloseHandle(first) || !CloseHandle(second) || !CloseHandle(reader))ExitProcess(147);
    if(OpenEventW(SYNCHRONIZE,FALSE,bare) || GetLastError()!=ERROR_FILE_NOT_FOUND)ExitProcess(148);
    HANDLE fresh=CreateEventW(NULL,FALSE,TRUE,bare);
    if(!fresh || WaitForSingleObject(fresh,0)!=WAIT_OBJECT_0 ||
       WaitForSingleObject(fresh,0)!=WAIT_TIMEOUT || !CloseHandle(fresh))ExitProcess(149);
    static const char line[]="[W-EVENT] x86 named=1 fragments=1 local_alias=1 rights=1 reset=1 lifetime=1 PASS\n";
    DWORD written=0;
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),line,sizeof(line)-1,&written,NULL) ||
       written!=sizeof(line)-1)ExitProcess(150);
    ExitProcess(0);
}
