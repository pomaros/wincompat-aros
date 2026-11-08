/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static char output[8192];static size_t used;static HANDLE done;
static void save(void){DWORD n;HANDLE f=CreateFileW(L"C:\\cef-probe\\visible-zero-wait.txt",GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,0,NULL);if(f!=INVALID_HANDLE_VALUE){WriteFile(f,output,(DWORD)used,&n,NULL);CloseHandle(f);}}
static DWORD WINAPI guard(void*p){(void)p;if(WaitForSingleObject(done,15000)==WAIT_TIMEOUT)TerminateProcess(GetCurrentProcess(),124);return 0;}
int main(void){done=CreateEventW(NULL,TRUE,FALSE,NULL);HANDLE thread=CreateThread(NULL,0,guard,NULL,0,NULL);if(!done||!thread)return 2;WNDCLASSW c={0};c.lpfnWndProc=DefWindowProcW;c.hInstance=GetModuleHandleW(NULL);c.lpszClassName=L"AROS zero wait";if(!RegisterClassW(&c))return 3;HWND w=CreateWindowW(c.lpszClassName,L"AROS visible zero wait",WS_OVERLAPPEDWINDOW|WS_VISIBLE,700,500,220,120,NULL,NULL,c.hInstance,NULL);if(!w)return 4;HANDLE event=CreateEventW(NULL,TRUE,FALSE,NULL);if(!event)return 5;MSG m;while(PeekMessageW(&m,NULL,0,0,PM_REMOVE))DispatchMessageW(&m);used=snprintf(output,sizeof(output),"VISIBLE_ZERO_WAIT entered\r\n");save();
 for(unsigned phase=0;phase<3;phase++){ULONGLONG start=GetTickCount64();DWORD codes[5];for(unsigned i=0;i<5;i++){codes[i]=phase==0?WaitForSingleObject(event,0):MsgWaitForMultipleObjectsEx(0,NULL,0,QS_ALLINPUT,phase==1?0:MWMO_ALERTABLE);used+=snprintf(output+used,sizeof(output)-used,"PHASE %u sample=%u result=%lu elapsed_ms=%llu\r\n",phase,i,codes[i],(unsigned long long)(GetTickCount64()-start));save();}}
 SetEvent(done);WaitForSingleObject(thread,3000);CloseHandle(thread);CloseHandle(done);CloseHandle(event);DestroyWindow(w);return 0;}
