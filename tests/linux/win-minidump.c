/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Capture a Wine process's threads, modules and stacks after a recorded hang. */
#include <windows.h>
#include <dbghelp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    char *tail = NULL;
    DWORD pid = !strcmp(argv[1], "self") ? GetCurrentProcessId() : strtoul(argv[1], &tail, 10);
    if (!pid || (tail && *tail)) return 2;
    HANDLE process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | PROCESS_DUP_HANDLE, FALSE, pid);
    if (!process) { printf("DUMP open_process error=%lu\n", GetLastError()); return 3; }
    HANDLE file = CreateFileA(argv[2], GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) { printf("DUMP create error=%lu\n", GetLastError()); CloseHandle(process); return 4; }
    printf("DUMP begin pid=%lu path=%s\n", pid, argv[2]); fflush(stdout);
    BOOL okay = MiniDumpWriteDump(process, pid, file, MiniDumpNormal | MiniDumpWithThreadInfo, NULL, NULL, NULL);
    DWORD error = okay ? 0 : GetLastError();
    LARGE_INTEGER bytes = {0}; GetFileSizeEx(file, &bytes);
    if (okay && !FlushFileBuffers(file)) { okay = FALSE; error = GetLastError(); }
    CloseHandle(file); CloseHandle(process);
    printf("DUMP result=%s error=%lu bytes=%llu\n", okay ? "PASS" : "FAIL", error, (unsigned long long)bytes.QuadPart);
    return okay ? 0 : 5;
}
