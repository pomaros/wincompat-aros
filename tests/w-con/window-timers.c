/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
void mainCRTStartup(void)
{
    WNDCLASSW wc={0};wc.hInstance=GetModuleHandleW(NULL);wc.lpfnWndProc=DefWindowProcW;
    wc.lpszClassName=L"PomTimerProbe";
    if(!RegisterClassW(&wc))ExitProcess(0x20000u|GetLastError());
    HWND win=CreateWindowExW(0,wc.lpszClassName,L"",WS_POPUP,0,0,1,1,NULL,NULL,wc.hInstance,NULL);
    if(!win)ExitProcess(0x30000u|GetLastError());
    if(SetTimer(win,17,20,NULL)!=17)ExitProcess(181);
    MSG msg;
    if(GetMessageW(&msg,win,WM_TIMER,WM_TIMER)!=1 || msg.hwnd!=win || msg.message!=WM_TIMER || msg.wParam!=17 || msg.lParam)ExitProcess(182);
    if(SetTimer(win,17,2000,NULL)!=17 || PeekMessageW(&msg,win,WM_TIMER,WM_TIMER,PM_NOREMOVE))ExitProcess(183);
    if(!KillTimer(win,17))ExitProcess(184);
    UINT_PTR id=SetTimer(NULL,0,20,NULL);if(!id)ExitProcess(185);
    if(GetMessageW(&msg,(HWND)-1,WM_TIMER,WM_TIMER)!=1 || msg.hwnd || msg.message!=WM_TIMER || msg.wParam!=id)ExitProcess(186);
    if(!KillTimer(NULL,id) || !DestroyWindow(win) || !UnregisterClassW(wc.lpszClassName,wc.hInstance))ExitProcess(187);
    static const char line[]="[W-TIMER] x86 window=1 thread=1 wake=1 cancel=1 PASS\n";DWORD written=0;
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),line,sizeof(line)-1,&written,NULL) || written!=sizeof(line)-1)ExitProcess(188);
    ExitProcess(0);
}
