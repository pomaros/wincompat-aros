/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
void mainCRTStartup(void)
{
    WNDCLASSW wc={0};wc.hInstance=GetModuleHandleW(NULL);wc.lpfnWndProc=DefWindowProcW;
    wc.lpszClassName=L"PomGdiFontProbe";
    if(!RegisterClassW(&wc))ExitProcess(221);
    HWND win=CreateWindowExW(0,wc.lpszClassName,L"",WS_POPUP,0,0,1,1,NULL,NULL,wc.hInstance,NULL);
    if(!win)ExitProcess(222);
    HDC dc=GetDC(win);if(!dc)ExitProcess(223);
    HDC memory=CreateCompatibleDC(dc);if(!memory)ExitProcess(224);
    TEXTMETRICW metrics;
    if(!GetTextMetricsW(memory,&metrics) || metrics.tmHeight<=0 || metrics.tmAscent<=0)ExitProcess(225);
    static const WCHAR sample[]=L"Wine \x00e9\x03b1";SIZE size;
    if(!GetTextExtentPoint32W(memory,sample,7,&size) || size.cx<=0 || size.cy<=0)ExitProcess(226);
    if(!DeleteDC(memory) || !ReleaseDC(win,dc) || !DestroyWindow(win) || !UnregisterClassW(wc.lpszClassName,wc.hInstance))ExitProcess(227);
    static const char text[]="[W-GDI] dc=1 font=1 unicode=1 cleanup=1 PASS\n";DWORD written=0;
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),text,sizeof(text)-1,&written,NULL) || written!=sizeof(text)-1)ExitProcess(228);
    ExitProcess(0);
}
