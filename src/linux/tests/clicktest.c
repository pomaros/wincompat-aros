/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * Mouse input through the AROS user driver: a 400x300 window at 300,200
 * prints the screen metrics Wine uses, then every mouse message it gets with
 * the cursor position. Click inside it from the host (linux-vm.py click).
 * Prints CLICKTEST lines; exits after the first left button up or 120 s. */
#include <windows.h>
#include <stdio.h>

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    POINT p; GetCursorPos(&p);
    switch (m) {
    case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_MOUSEACTIVATE: case WM_ACTIVATE: case WM_NCHITTEST:
        printf("CLICKTEST msg %04x client %d,%d cursor %ld,%ld\n", m, (short)LOWORD(l), (short)HIWORD(l), p.x, p.y);
        fflush(stdout);
        if (m == WM_LBUTTONUP) PostQuitMessage(0);
        break;
    case WM_TIMER: PostQuitMessage(1); break;
    }
    return DefWindowProcA(h, m, w, l);
}

int main(void)
{
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "clicktest";
    wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH); wc.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW);
    RegisterClassA(&wc);
    RECT v; GetWindowRect(GetDesktopWindow(), &v);
    printf("CLICKTEST screen %d x %d virtual %d,%d %d x %d desktop %ld,%ld-%ld,%ld\n", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
           GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN), GetSystemMetrics(SM_CXVIRTUALSCREEN),
           GetSystemMetrics(SM_CYVIRTUALSCREEN), v.left, v.top, v.right, v.bottom);
    HWND h = CreateWindowExA(0, "clicktest", "clicktest", WS_POPUP | WS_VISIBLE, 300, 200, 400, 300, NULL, NULL, wc.hInstance, NULL);
    SetTimer(h, 1, 120000, NULL);
    puts("CLICKTEST ready"); fflush(stdout);
    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    puts(msg.wParam ? "CLICKTEST timeout" : "CLICKTEST done");
    return 0;
}
