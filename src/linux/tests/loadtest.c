/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * loadtest DLL [EXPORT]...: LoadLibrary a DLL in this architecture, report the
 * Windows error, the loaded path and whether each named export resolves.
 * Run it with WINEDEBUG=warn+module to see which dependency is missing. */
#include <windows.h>
#include <stdio.h>

int wmain(int argc, WCHAR **argv)
{
    if (argc < 2) { printf("usage: loadtest DLL [EXPORT]...\n"); return 2; }
    HMODULE m = LoadLibraryW(argv[1]);
    if (!m) {
        DWORD e = GetLastError();
        WCHAR text[512] = L"";
        FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, e, 0, text, 512, NULL);
        printf("LOADTEST FAIL %ls error %lu: %ls\n", argv[1], (unsigned long)e, text);
        return 1;
    }
    WCHAR path[MAX_PATH] = L"";
    GetModuleFileNameW(m, path, MAX_PATH);
    printf("LOADTEST OK %ls at %p from %ls\n", argv[1], (void *)m, path);
    int bad = 0;
    for (int i = 2; i < argc; ++i) {
        char name[256];
        WideCharToMultiByte(CP_ACP, 0, argv[i], -1, name, sizeof(name), NULL, NULL);
        FARPROC f = GetProcAddress(m, name);
        printf("  %s %s\n", f ? "export" : "MISSING", name);
        if (!f) bad = 1;
    }
    return bad;
}
