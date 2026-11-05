/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static HANDLE start_event;
static DWORD values[2];
#if defined(__aarch64__)
#define PROBE_ARCH "ARM64"
#define PROBE_ID "W-CON"
#elif defined(__x86_64__)
#define PROBE_ARCH "x64"
#define PROBE_ID "W-XLT"
#elif defined(__i386__)
#define PROBE_ARCH "x86"
#define PROBE_ID "W-WOW"
#else
#error Unsupported acceptance architecture
#endif
static const char content[] = "PomAROS Wine " PROBE_ARCH " file roundtrip\n";
/* Keep a real absolute data pointer so execution verifies PE relocation. */
static const char *volatile file_payload = content;
static DWORD WINAPI worker(void *argument)
{
    ULONG_PTR id = (ULONG_PTR)argument;
    if (WaitForSingleObject(start_event, 10000) != WAIT_OBJECT_0) return 41;
    values[id] = 100 + (DWORD)id;
    return 0;
}
static void fail(UINT code) { ExitProcess(code); }
#ifdef PROBE_EXCEPTIONS
/* Hardware exceptions reach the vectored handler through the real ntdll
 * dispatcher: a write through a null register is retargeted and continued,
 * and a breakpoint is continued past the trap instruction. */
static DWORD scratch, access_violations, breakpoints;
static LONG CALLBACK vectored(EXCEPTION_POINTERS *pointers)
{
    EXCEPTION_RECORD *record = pointers->ExceptionRecord;
    CONTEXT *context = pointers->ContextRecord;
    if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) {
        if (record->NumberParameters != 2) fail(55);
        if (record->ExceptionInformation[0] != EXCEPTION_WRITE_FAULT) fail(56);
        if (record->ExceptionInformation[1] != 0) fail(57);
#if defined(__aarch64__)
        if ((ULONG_PTR)record->ExceptionAddress != context->Pc || context->X0 != 0) fail(51);
        context->X0 = (ULONG_PTR)&scratch;
#else
        if ((ULONG_PTR)record->ExceptionAddress != context->Rip || context->Rax != 0) fail(51);
        context->Rax = (ULONG_PTR)&scratch;
#endif
        ++access_violations;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (record->ExceptionCode == EXCEPTION_BREAKPOINT) {
        ++breakpoints;
#if !defined(__aarch64__)
        /* Box64EC resumes at the int3 itself; a continued breakpoint skips it. */
        if (*(const BYTE *)context->Rip == 0xcc) context->Rip += 1;
#endif
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
static void exceptions(void)
{
    if (!AddVectoredExceptionHandler(1, vectored)) fail(52);
#if defined(__aarch64__)
    __asm__ volatile("mov x0, #0\n\tmov w1, #0x77\n\tstr w1, [x0]" : : : "x0", "x1", "memory");
#else
    __asm__ volatile("xorl %%eax, %%eax\n\tmovl $0x77, (%%rax)" : : : "rax", "memory");
#endif
    if (scratch != 0x77 || access_violations != 1) fail(53);
#if defined(__aarch64__)
    __asm__ volatile("brk #0xf000" : : : "memory");
#else
    __asm__ volatile("int3" : : : "memory");
#endif
    if (breakpoints != 1 || access_violations != 1) fail(54);
}
#define PROBE_EXCEPTION_OUTPUT " av=1 brk=1"
#else
#define PROBE_EXCEPTION_OUTPUT ""
#endif
#ifdef PROBE_CPU
#include "cpu.h"
#if defined(__x86_64__)
#define PROBE_CPU_OUTPUT " cpu=1 order=1 x87=1 simd=0x0000"
#else
#define PROBE_CPU_OUTPUT " cpu=1 order=1 simd=0x0000"
#endif
#else
#define PROBE_CPU_OUTPUT ""
#endif
void mainCRTStartup(void)
{
    DWORD count, exits[2];
    char buffer[sizeof(content)];
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE file = CreateFileW(L"w-con-roundtrip.txt", GENERIC_READ | GENERIC_WRITE,
        0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) fail(10);
    if (!WriteFile(file, file_payload, sizeof(content)-1, &count, NULL) || count != sizeof(content)-1) fail(11);
    if (SetFilePointer(file, 0, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER) fail(12);
    if (!ReadFile(file, buffer, sizeof(buffer), &count, NULL) || count != sizeof(content)-1) fail(13);
    for (DWORD i=0; i<count; ++i) if (buffer[i] != content[i]) fail(14);
    if (!CloseHandle(file)) fail(15);
    start_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!start_event) fail(20);
    HANDLE threads[2];
    for (ULONG_PTR i=0; i<2; ++i) {
        threads[i] = CreateThread(NULL, 0, worker, (void *)i, 0, NULL);
        if (!threads[i]) fail(21);
    }
    if (!SetEvent(start_event)) fail(22);
    if (WaitForMultipleObjects(2, threads, TRUE, 10000) != WAIT_OBJECT_0) fail(23);
    for (DWORD i=0; i<2; ++i) {
        if (!GetExitCodeThread(threads[i], &exits[i]) || exits[i] || values[i] != 100+i) fail(24);
        if (!CloseHandle(threads[i])) fail(25);
    }
    if (!CloseHandle(start_event)) fail(26);
#ifdef PROBE_EXCEPTIONS
    exceptions();
#endif
    static char passed[] = "[" PROBE_ID "] " PROBE_ARCH " file=roundtrip threads=2 synchronized=1 joined=2" PROBE_EXCEPTION_OUTPUT PROBE_CPU_OUTPUT " PASS\n";
#ifdef PROBE_CPU
    {
        unsigned mask = cpu_workload();
        char *digits = passed + sizeof(passed) - 1 - sizeof(" PASS\n") + 1 - 4;
        for (int i = 0; i < 4; ++i) digits[i] = "0123456789abcdef"[(mask >> (12 - 4 * i)) & 15];
    }
#endif
    if (!WriteFile(output, passed, sizeof(passed)-1, &count, NULL) || count != sizeof(passed)-1) fail(30);
    ExitProcess(0);
}
