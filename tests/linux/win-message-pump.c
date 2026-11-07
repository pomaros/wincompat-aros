/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Check message-only windows, cross-thread posting and timer wakeups. */
#include <windows.h>
#include <stdio.h>
static HWND window;
static unsigned posted,timed;
static LRESULT CALLBACK procedure(HWND hwnd,UINT message,WPARAM w,LPARAM l)
{
    if(message==WM_APP+1){++posted;return 0;}
    if(message==WM_TIMER && w==1){KillTimer(hwnd,1);++timed;return 0;}
    return DefWindowProcW(hwnd,message,w,l);
}
static DWORD WINAPI worker(void *unused)
{(void)unused;Sleep(100);return PostMessageW(window,WM_APP+1,0,0)?0:20;}
static int receive(unsigned *counter)
{
    ULONGLONG end=GetTickCount64()+5000;
    while(!*counter){
        ULONGLONG now=GetTickCount64();if(now>=end)return 22;
        DWORD wait=MsgWaitForMultipleObjectsEx(0,NULL,(DWORD)(end-now),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if(wait!=WAIT_OBJECT_0){printf("MESSAGE_PUMP wait=%lu error=%lu\n",wait,GetLastError());return 20;}
        MSG message;while(PeekMessageW(&message,NULL,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}
    }
    return *counter==1?0:21;
}
int main(void)
{
    WNDCLASSW cls={0};cls.lpfnWndProc=procedure;cls.hInstance=GetModuleHandleW(NULL);cls.lpszClassName=L"AROS message pump probe";
    if(!RegisterClassW(&cls))return 2;
    window=CreateWindowW(cls.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,NULL,cls.hInstance,NULL);if(!window)return 3;
    MSG message;while(PeekMessageW(&message,NULL,0,0,PM_REMOVE))DispatchMessageW(&message);
    HANDLE thread=CreateThread(NULL,0,worker,NULL,0,NULL);if(!thread)return 4;
    int result=receive(&posted);DWORD exit=20;WaitForSingleObject(thread,5000);GetExitCodeThread(thread,&exit);CloseHandle(thread);
    if(!result && exit)result=5;
    if(!result){if(!SetTimer(window,1,100,NULL))result=6;else result=receive(&timed);}
    DestroyWindow(window);UnregisterClassW(cls.lpszClassName,cls.hInstance);
    printf("MESSAGE_PUMP posted=%u timer=%u result=%d\n",posted,timed,result);return result;
}
