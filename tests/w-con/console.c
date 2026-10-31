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
    static const char passed[] = "[" PROBE_ID "] " PROBE_ARCH " file=roundtrip threads=2 synchronized=1 joined=2 PASS\n";
    if (!WriteFile(output, passed, sizeof(passed)-1, &count, NULL) || count != sizeof(passed)-1) fail(30);
    ExitProcess(0);
}
