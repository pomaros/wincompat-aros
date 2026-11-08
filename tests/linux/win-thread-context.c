/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <windows.h>
#include <stdio.h>

static volatile LONG count, stop;
static DWORD WINAPI worker(void *arg)
{
    (void)arg;
    while (!InterlockedCompareExchange(&stop, 0, 0)) {
        InterlockedIncrement(&count);
        Sleep(1);
    }
    return 0;
}
int main(void)
{
    DWORD tid, code;
    HANDLE thread = CreateThread(NULL, 0, worker, NULL, 0, &tid);
    if (!thread) return 2;
    printf("THREAD_CONTEXT START pid=%lu tid=%lu\n", GetCurrentProcessId(), tid);
    fflush(stdout);
    ULONGLONG end = GetTickCount64() + 10000;
    while (!InterlockedCompareExchange(&count, 0, 0) && GetTickCount64() < end) Sleep(1);
    if (!count) return 3;
    for (int i = 0; i < 3; ++i) {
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
    puts("THREAD_CONTEXT PASS suspended context and resumed progress, three rounds, joined worker");
    return 0;
}
