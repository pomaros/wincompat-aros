/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static volatile LONG count, stop;
static int jit;
static DWORD WINAPI worker(void *arg)
{
    (void)arg;
    while (!InterlockedCompareExchange(&stop, 0, 0)) {
        if (jit) {
            unsigned char *code = VirtualAlloc(NULL, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
            if (!code) return 11;
#if defined(_M_ARM64) || defined(__aarch64__)
            const DWORD instructions[] = {0x52801220, 0xd65f03c0}; /* mov w0,145; ret */
#else
            const unsigned char instructions[] = {0xb8, 145, 0, 0, 0, 0xc3};
#endif
            memcpy(code, instructions, sizeof(instructions));
            DWORD old;
            if (!VirtualProtect(code, 4096, PAGE_EXECUTE_READ, &old) ||
                !FlushInstructionCache(GetCurrentProcess(), code, sizeof(instructions))) return 12;
            if (((int (*)(void))code)() != 145) return 13;
            if (!VirtualFree(code, 0, MEM_RELEASE)) return 14;
        } else Sleep(1);
        InterlockedIncrement(&count);
    }
    return 0;
}
int main(int argc, char **argv)
{
    jit = argc == 2 && !strcmp(argv[1], "--jit");
    if (argc != 1 && !jit) return 1;
    DWORD tid, code;
    HANDLE thread = CreateThread(NULL, 0, worker, NULL, 0, &tid);
    if (!thread) return 2;
    printf("THREAD_CONTEXT START pid=%lu tid=%lu jit=%d\n", GetCurrentProcessId(), tid, jit);
    fflush(stdout);
    ULONGLONG end = GetTickCount64() + 10000;
    while (!InterlockedCompareExchange(&count, 0, 0) && GetTickCount64() < end) Sleep(1);
    if (!count) return 3;
    for (int i = 0; i < (jit ? 32 : 3); ++i) {
        printf("THREAD_CONTEXT SUSPEND round=%d\n", i); fflush(stdout);
        if (SuspendThread(thread) != 0) return 4;
        CONTEXT context = {0};
        context.ContextFlags = CONTEXT_FULL;
        printf("THREAD_CONTEXT QUERY round=%d\n", i); fflush(stdout);
        if (!GetThreadContext(thread, &context)) return 5;
#if defined(_M_ARM64) || defined(__aarch64__)
        unsigned long long pc = context.Pc, sp = context.Sp;
#else
        unsigned long long pc = context.Eip, sp = context.Esp;
#endif
        printf("THREAD_CONTEXT CAPTURE round=%d pc=%llx sp=%llx\n", i, pc, sp); fflush(stdout);
        if (!pc || !sp) return 6;
        LONG before = InterlockedCompareExchange(&count, 0, 0);
        Sleep(20);
        if (InterlockedCompareExchange(&count, 0, 0) != before) return 7;
        if (ResumeThread(thread) != 1) return 8;
        end = GetTickCount64() + 10000;
        while (InterlockedCompareExchange(&count, 0, 0) == before && GetTickCount64() < end) Sleep(1);
        if (count == before) return 9;
    }
    InterlockedExchange(&stop, 1);
    if (WaitForSingleObject(thread, 10000) != WAIT_OBJECT_0 || !GetExitCodeThread(thread, &code) || code) return 10;
    CloseHandle(thread);
    printf("THREAD_CONTEXT PASS suspended context and resumed progress, rounds=%d jit=%d joined worker\n", jit ? 32 : 3, jit);
    return 0;
}
