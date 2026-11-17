/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 */
#include <windows.h>

static BOOL painted;
static BOOL sampled;

static void report(const char *message, DWORD size)
{
    DWORD written;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), message, size, &written, NULL);
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    static const COLORREF colors[] = { RGB(38, 166, 111), RGB(219, 83, 51), RGB(63, 98, 204) };

    switch (message)
    {
    case WM_PAINT:
    {
        PAINTSTRUCT paint;
        RECT client;
        HDC dc = BeginPaint(window, &paint);
        unsigned int i;
        BOOL ok = dc && GetClientRect(window, &client);
        for (i = 0; ok && i < 3; ++i)
        {
            RECT stripe = { client.right * (int)i / 3, 0, client.right * ((int)i + 1) / 3, client.bottom };
            HBRUSH brush = CreateSolidBrush(colors[i]);
            ok = brush && FillRect(dc, &stripe, brush) &&
                 GetPixel(dc, (stripe.left + stripe.right) / 2, client.bottom / 2) == colors[i];
            if (brush) DeleteObject(brush);
        }
        EndPaint(window, &paint);
        if (!painted && ok) report("WINE_GDI_PAINT_OK\n", sizeof("WINE_GDI_PAINT_OK\n") - 1);
        painted = TRUE;
        sampled = ok;
        return 0;
    }
    case WM_TIMER:
        KillTimer(window, 1);
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(painted && sampled ? 0 : 4);
        return 0;
    default:
        return DefWindowProcW(window, message, wparam, lparam);
    }
}

void entry(void)
{
    WNDCLASSW cls = {0};
    MSG msg;
    HWND window;
    int result;

    cls.hInstance = GetModuleHandleW(NULL);
    cls.lpfnWndProc = window_proc;
    cls.lpszClassName = L"WineGdiPresent";
    if (!RegisterClassW(&cls)) ExitProcess(2);
    window = CreateWindowExW(0, cls.lpszClassName, L"Wine GDI presentation",
                             WS_OVERLAPPEDWINDOW, 100, 110, 480, 260,
                             NULL, NULL, cls.hInstance, NULL);
    if (!window || !SetTimer(window, 1, 8000, NULL)) ExitProcess(3);
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    while ((result = GetMessageW(&msg, NULL, 0, 0)) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    ExitProcess(result < 0 ? 5 : (DWORD)msg.wParam);
}
