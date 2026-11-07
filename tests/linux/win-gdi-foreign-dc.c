/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Same-process and foreign-process drawing to one child window DC. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

static const COLORREF blue=RGB(30,60,220),green=RGB(20,190,70);
static int draw(HWND window,int x,COLORREF color)
{
    HDC dc=GetDC(window);if (!dc) return 0;
    RECT rect={x,20,x+80,100};HBRUSH brush=CreateSolidBrush(color);
    BOOL ok=FillRect(dc,&rect,brush);DeleteObject(brush);GdiFlush();
    COLORREF pixel=GetPixel(dc,x+20,40);
    printf("DRAW pid=%lu hwnd=%p ok=%d pixel=%lx expected=%lx\n",GetCurrentProcessId(),window,ok,pixel,color);
    ReleaseDC(window,dc);return ok && pixel==color;
}
static COLORREF pixel(HWND window,int x)
{
    HDC dc=GetDC(window);if (!dc) return CLR_INVALID;
    COLORREF result=GetPixel(dc,x,40);ReleaseDC(window,dc);return result;
}
static void pump(void)
{
    MSG msg;
    while (PeekMessageW(&msg,NULL,0,0,PM_REMOVE)) {TranslateMessage(&msg);DispatchMessageW(&msg);}
}
int main(int argc,char **argv)
{
    if (argc==2) return draw((HWND)(uintptr_t)strtoul(argv[1],NULL,16),130,green) ? 0 : 2;
    HINSTANCE instance=GetModuleHandleW(NULL);
    WNDCLASSW cls={0};cls.lpfnWndProc=DefWindowProcW;cls.hInstance=instance;
    cls.lpszClassName=L"AROSGdiForeignDc";cls.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
    if (!RegisterClassW(&cls)) return 10;
    HWND parent=CreateWindowW(cls.lpszClassName,L"AROS GDI foreign DC",WS_OVERLAPPEDWINDOW|WS_VISIBLE,
        80,80,420,300,NULL,NULL,instance,NULL);
    HWND child=CreateWindowW(L"STATIC",L"",WS_CHILD|WS_VISIBLE,10,10,360,180,parent,NULL,instance,NULL);
    if (!parent || !child) return 11;
    UpdateWindow(parent);UpdateWindow(child);pump();
    int local=draw(child,20,blue);COLORREF before=pixel(child,150);
    WCHAR path[MAX_PATH],command[512];GetModuleFileNameW(NULL,path,MAX_PATH);
    _snwprintf(command,512,L"\"%ls\" %lx",path,(unsigned long)(uintptr_t)child);
    STARTUPINFOW startup={0};startup.cb=sizeof(startup);PROCESS_INFORMATION worker={0};
    if (!CreateProcessW(NULL,command,NULL,NULL,TRUE,0,NULL,NULL,&startup,&worker)) return 12;
    ULONGLONG end=GetTickCount64()+15000;
    while (WaitForSingleObject(worker.hProcess,0)==WAIT_TIMEOUT && GetTickCount64()<end) {pump();Sleep(10);}
    DWORD status=124;
    if (!GetExitCodeProcess(worker.hProcess,&status) || status==STILL_ACTIVE) {TerminateProcess(worker.hProcess,124);status=124;}
    CloseHandle(worker.hProcess);CloseHandle(worker.hThread);pump();
    COLORREF after=pixel(child,150);int foreign=after==green;
    printf("GDI-FOREIGN local=%d before=%lx after=%lx expected=%lx worker=%lu %s\n",
        local,before,after,green,status,local && foreign && !status ? "PASS" : "FAIL");
    end=GetTickCount64()+10000;
    while (GetTickCount64()<end) {pump();Sleep(10);}
    DestroyWindow(parent);return local && foreign && !status ? 0 : 1;
}
