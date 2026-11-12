/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Read an identified i386 ntdll critical section; never change the target. */
#include <windows.h>
#include <tlhelp32.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    char *end;
    unsigned long pid = strtoul(argv[1], &end, 0);
    if (!pid || *end) return 2;
    unsigned long rva = strtoul(argv[2], &end, 0);
    if (*end) return 2;
    HANDLE process = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!process) return 5;
    HANDLE modules = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (modules == INVALID_HANDLE_VALUE) { CloseHandle(process); return 3; }
    MODULEENTRY32W entry = {0}; entry.dwSize = sizeof(entry);
    uintptr_t base = 0;
    for (BOOL more = Module32FirstW(modules, &entry); more; more = Module32NextW(modules, &entry))
        if (!_wcsicmp(entry.szModule, L"ntdll.dll") && rva < entry.modBaseSize &&
            sizeof(CRITICAL_SECTION) <= entry.modBaseSize - rva) {
            /* WoW64 can enumerate both native and i386 ntdll under this name. */
            IMAGE_DOS_HEADER dos; IMAGE_NT_HEADERS32 nt; SIZE_T got;
            if (!ReadProcessMemory(process, entry.modBaseAddr, &dos, sizeof(dos), &got) || got != sizeof(dos) ||
                dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < 0 ||
                (DWORD)dos.e_lfanew > entry.modBaseSize || sizeof(nt) > entry.modBaseSize - (DWORD)dos.e_lfanew ||
                !ReadProcessMemory(process, entry.modBaseAddr + dos.e_lfanew, &nt, sizeof(nt), &got) || got != sizeof(nt) ||
                nt.Signature != IMAGE_NT_SIGNATURE || nt.FileHeader.Machine != IMAGE_FILE_MACHINE_I386) continue;
            base = (uintptr_t)entry.modBaseAddr; break;
        }
    CloseHandle(modules);
    if (!base || rva > UINTPTR_MAX - base) { CloseHandle(process); return 4; }
    CRITICAL_SECTION first = {0}, second = {0}; SIZE_T got;
    BOOL okay = ReadProcessMemory(process, (void *)(base + rva), &first, sizeof(first), &got) && got == sizeof(first) &&
        ReadProcessMemory(process, (void *)(base + rva), &second, sizeof(second), &got) && got == sizeof(second);
    CloseHandle(process);
    if (!okay) return 6;
    BOOL stable = first.LockCount == second.LockCount && first.RecursionCount == second.RecursionCount &&
        first.OwningThread == second.OwningThread && first.LockSemaphore == second.LockSemaphore;
    printf("LOCK_OWNER pid=%lu ntdll_base=%lx rva=%lx stable=%d lock_count=%ld recursion=%ld owner_tid=%lu semaphore=%lx\n",
        pid, (unsigned long)base, rva, stable, second.LockCount, second.RecursionCount,
        (unsigned long)(uintptr_t)second.OwningThread, (unsigned long)(uintptr_t)second.LockSemaphore);
    return stable ? 0 : 7;
}
