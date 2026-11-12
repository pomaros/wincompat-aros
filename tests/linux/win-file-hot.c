/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Identify actual file reads on one i386 thread without retaining file data. */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

int main(int argc, char **argv)
{
    if (argc != 4) return 2;
    DWORD pid = strtoul(argv[1], NULL, 0), tid = strtoul(argv[2], NULL, 0);
    unsigned rounds = strtoul(argv[3], NULL, 0);
    if (!pid || !tid || !rounds || rounds > 32) return 2;
    HANDLE process = OpenProcess(PROCESS_VM_READ | PROCESS_DUP_HANDLE | PROCESS_QUERY_INFORMATION, FALSE, pid);
    HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, tid);
    if (!process || !thread || GetProcessIdOfThread(thread) != pid) return 3;
    HANDLE modules = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (modules == INVALID_HANDLE_VALUE) return 4;
    MODULEENTRY32W entry = {0}; entry.dwSize = sizeof(entry);
    uintptr_t base = 0;
    for (BOOL more = Module32FirstW(modules, &entry); more; more = Module32NextW(modules, &entry))
        if (!_wcsicmp(entry.szModule, L"ntdll.dll")) {
            IMAGE_DOS_HEADER dos; IMAGE_NT_HEADERS32 nt; SIZE_T got;
            if (ReadProcessMemory(process, entry.modBaseAddr, &dos, sizeof(dos), &got) && got == sizeof(dos) &&
                dos.e_magic == IMAGE_DOS_SIGNATURE && dos.e_lfanew > 0 &&
                (DWORD)dos.e_lfanew < entry.modBaseSize - sizeof(nt) &&
                ReadProcessMemory(process, entry.modBaseAddr + dos.e_lfanew, &nt, sizeof(nt), &got) && got == sizeof(nt) &&
                nt.Signature == IMAGE_NT_SIGNATURE && nt.FileHeader.Machine == IMAGE_FILE_MACHINE_I386) {
                base = (uintptr_t)entry.modBaseAddr; break;
            }
        }
    CloseHandle(modules);
    if (!base) return 5;
    HMODULE local = GetModuleHandleW(L"ntdll.dll");
    uintptr_t read_rva = (uintptr_t)GetProcAddress(local, "NtReadFile") - (uintptr_t)local;
    BYTE expected[16], actual[16]; SIZE_T got;
    memcpy(expected, (BYTE *)local + read_rva, sizeof(expected));
    if (!ReadProcessMemory(process, (void *)(base + read_rva), actual, sizeof(actual), &got) || got != sizeof(actual)) return 5;
    /* The dispatch target is relocated; the syscall opcode/number and ret are
     * sufficient here only because both DLLs are from this session's cohort. */
    if (memcmp(expected, actual, 5) || actual[10] != 0xff || actual[11] != 0xd2 || actual[12] != 0xc2) return 5;
    printf("FILE_HOT pid=%lu tid=%lu ntdll=%lx read_rva=%lx rounds=%u\n", pid, tid, (unsigned long)base, (unsigned long)read_rva, rounds);
    for (unsigned i = 0; i < rounds; ++i) {
        CONTEXT context = {0}; context.ContextFlags = CONTEXT_CONTROL;
        DWORD words[10] = {0};
        ULONGLONG start = GetTickCount64();
        DWORD previous = SuspendThread(thread);
        if (previous == (DWORD)-1) return 6;
        BOOL okay = GetThreadContext(thread, &context);
        BOOL read_call = okay && context.Eip == base + read_rva + 12;
        BOOL stack = read_call && ReadProcessMemory(process, (void *)(uintptr_t)context.Esp, words, sizeof(words), &got) && got == sizeof(words);
        DWORD resumed = ResumeThread(thread);
        ULONGLONG paused = GetTickCount64() - start;
        if (resumed != previous + 1 || !okay) return 7;
        printf("FILE_HOT sample=%u pc_rva=%lx paused_ms=%llu read=%d", i, (unsigned long)(context.Eip-base), paused, stack);
        if (stack) {
            HANDLE copy = NULL; WCHAR path[1024];
            if (DuplicateHandle(process, (HANDLE)(uintptr_t)words[1], GetCurrentProcess(), &copy, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
                DWORD count = GetFinalPathNameByHandleW(copy, path, 1024, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
                printf(" handle=%lx bytes=%lu", words[1], words[7]);
                if (count && count < 1024) printf(" path=%ls", path);
                else printf(" path_error=%lu", GetLastError());
                CloseHandle(copy);
            } else printf(" handle=%lx duplicate_error=%lu", words[1], GetLastError());
        }
        puts(""); fflush(stdout);
        if (i + 1 < rounds) Sleep(250);
    }
    CloseHandle(thread); CloseHandle(process);
    puts("FILE_HOT DONE"); return 0;
}
