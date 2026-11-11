/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Identify visible windows without reading their titles or sending messages. */
#include <windows.h>
#include <stdio.h>
static unsigned count;
static BOOL CALLBACK window(HWND hwnd, LPARAM unused)
{
    (void)unused;
    if (!IsWindowVisible(hwnd)) return TRUE;
    DWORD pid = 0, tid = GetWindowThreadProcessId(hwnd, &pid);
    RECT r = {0}; GetWindowRect(hwnd, &r);
    printf("VISIBLE_WINDOW hwnd=%p pid=%lu tid=%lu rect=%ld,%ld,%ld,%ld\n",
           hwnd, pid, tid, r.left, r.top, r.right, r.bottom);
    fflush(stdout);
    return ++count < 128;
}
int main(void)
{
    BOOL okay = EnumWindows(window, 0);
    printf("WINDOW_ENUM result=%d count=%u error=%lu\n", okay, count, okay ? 0 : GetLastError());
    return okay ? 0 : 1;
}
