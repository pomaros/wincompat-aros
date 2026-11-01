/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * First GUI diagnostic, not the complete editor acceptance workload.
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>
#ifdef WGUI_LIFECYCLE
#include "lifecycle-output.h"
#endif
#ifdef WGUI_APP_FONT
extern const BYTE AppFontData[],AppFontDataEnd[];
static HANDLE app_font;
#endif
#ifdef WGUI_KEYBOARD_PROOF
/* Read-only debugger observation of real message dispatch and EDIT WM_GETTEXT.
 * The application never injects a key or fabricates a character. */
struct gui_key_probe { DWORD magic,keydown,keyup,chars,length;WCHAR text[64]; DWORD sysdown,sysup,lastsysvk,lastsyslp,syscommand,close,destroy; DWORD mousemove,leftdown,leftup,mousefocus; };
__declspec(dllexport) volatile struct gui_key_probe GuiKeyProbeState={0x57475549};
#endif
static HWND editor;
static unsigned paints;
static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wp, LPARAM lp)
{
#ifdef WGUI_KEYBOARD_PROOF
    if(message==WM_SYSCOMMAND)++GuiKeyProbeState.syscommand;
    if(message==WM_CLOSE)++GuiKeyProbeState.close;
    if(message==WM_DESTROY)++GuiKeyProbeState.destroy;
#endif
    switch (message)
    {
    case WM_CREATE:
        editor = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"Wine on AROS",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL,
                8, 8, 440, 240, window, (HMENU)1, GetModuleHandleW(0), 0);
        if (!editor) return -1;
        return 0;
    case WM_SIZE:
        if (editor) MoveWindow(editor, 8, 8, LOWORD(lp) > 16 ? LOWORD(lp)-16 : 1,
                              HIWORD(lp) > 16 ? HIWORD(lp)-16 : 1, TRUE);
        return 0;
    case WM_SETFOCUS:
        if (editor) SetFocus(editor);
        return 0;
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        if (!BeginPaint(window, &ps)) return 0;
        ++paints;
        EndPaint(window, &ps);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(paints ? 0 : 3);
        return 0;
    }
    return DefWindowProcW(window, message, wp, lp);
}
void mainCRTStartup(void)
{
    WNDCLASSW wc = {0};
    MSG msg;
    HWND window;
    int result;
    wc.lpfnWndProc = window_proc;
    wc.hInstance = GetModuleHandleW(0);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"PomAROSWineDiagnostic";
    if (!RegisterClassW(&wc)) ExitProcess(1);
#ifdef WGUI_APP_FONT
    DWORD fonts=0;
    app_font=AddFontMemResourceEx((void *)AppFontData,AppFontDataEnd-AppFontData,NULL,&fonts);
    if(!app_font || !fonts)ExitProcess(5);
#endif
    window = CreateWindowExW(0, wc.lpszClassName, L"Wine ARM64 — document probe",
                            WS_OVERLAPPEDWINDOW, 80, 60, 480, 320,
                            0, 0, wc.hInstance, 0);
    if (!window) ExitProcess(2);
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    while ((result = GetMessageW(&msg, 0, 0, 0)) > 0)
    {
#ifdef WGUI_KEYBOARD_PROOF
        if(msg.message==WM_SYSKEYDOWN) {
            ++GuiKeyProbeState.sysdown;
            GuiKeyProbeState.lastsysvk=(DWORD)msg.wParam;
            GuiKeyProbeState.lastsyslp=(DWORD)msg.lParam;
        }
        if(msg.message==WM_SYSKEYUP)++GuiKeyProbeState.sysup;
#endif
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
#ifdef WGUI_KEYBOARD_PROOF
        if(msg.hwnd==editor) {
#ifdef WGUI_POINTER_PROOF
            if(msg.message==WM_MOUSEMOVE)++GuiKeyProbeState.mousemove;
            if(msg.message==WM_LBUTTONDOWN)++GuiKeyProbeState.leftdown;
            if(msg.message==WM_LBUTTONUP) {
                ++GuiKeyProbeState.leftup;
                if(GetFocus()==editor)++GuiKeyProbeState.mousefocus;
            }
#endif
            if(msg.message==WM_KEYDOWN)++GuiKeyProbeState.keydown;
            if(msg.message==WM_KEYUP)++GuiKeyProbeState.keyup;
            if(msg.message==WM_CHAR) {
                GuiKeyProbeState.length=GetWindowTextW(editor,(WCHAR *)GuiKeyProbeState.text,64);
                ++GuiKeyProbeState.chars;
            }
        }
#endif
    }
#ifdef WGUI_APP_FONT
    if(!RemoveFontMemResourceEx(app_font))ExitProcess(6);
#endif
#ifdef WGUI_LIFECYCLE
    /* Evidence is emitted only after the real message loop has terminated.
     * Retained WM_CHAR text was read from EDIT before destruction. */
    static const WCHAR expected_text[]=L"aWine on AROS";
    static const char proof[]=WGUI_LIFECYCLE_OUTPUT;
    DWORD written=0;
    if(result || msg.wParam || GuiKeyProbeState.length!=13 ||
       !GuiKeyProbeState.keydown || !GuiKeyProbeState.keyup ||
       GuiKeyProbeState.chars!=1 || GuiKeyProbeState.syscommand!=1 ||
       GuiKeyProbeState.close!=1 || GuiKeyProbeState.destroy!=1)ExitProcess(7);
    for(unsigned i=0;i<sizeof(expected_text)/sizeof(expected_text[0]);++i)
        if(GuiKeyProbeState.text[i]!=expected_text[i])ExitProcess(8);
#ifdef WGUI_POINTER_PROOF
    if(!GuiKeyProbeState.mousemove || !GuiKeyProbeState.leftdown ||
       !GuiKeyProbeState.leftup || !GuiKeyProbeState.mousefocus)ExitProcess(10);
#endif
    HANDLE output=GetStdHandle(STD_OUTPUT_HANDLE);
    if(output==INVALID_HANDLE_VALUE || !output ||
       !WriteFile(output,proof,sizeof(proof)-1,&written,NULL) ||
       written!=sizeof(proof)-1)ExitProcess(9);
#endif
    ExitProcess(result < 0 ? 4 : (UINT)msg.wParam);
}
